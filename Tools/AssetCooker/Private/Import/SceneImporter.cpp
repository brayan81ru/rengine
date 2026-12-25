#include <Import/SceneImporter.h>

#include <Import/GlbValidator.h>
#include <Import/MaterialImporter.h>
#include <Import/SandboxIOSystem.h>
#include <Mesh/AffineTransform.h>

#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/texture.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace reality::cooker
{

namespace
{

constexpr std::size_t kMaxNodeInstances = 1'000'000;

using Vector = std::array<double, 3>;

Vector ToVector(const aiVector3D& v) noexcept
{
    return {static_cast<double>(v.x), static_cast<double>(v.y), static_cast<double>(v.z)};
}

double Dot(const Vector& a, const Vector& b) noexcept
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

Vector Cross(const Vector& a, const Vector& b) noexcept
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

// False, leaving out unchanged, if the vector has no direction. Adding zero turns -0.0 into +0.0.
bool Normalize(const Vector& v, float (&out)[3]) noexcept
{
    const double length = std::sqrt(Dot(v, v));
    if (!(length > 0.0) || !std::isfinite(length))
    {
        return false;
    }
    for (int i = 0; i < 3; ++i)
    {
        out[i] = static_cast<float>(v[static_cast<std::size_t>(i)] / length) + 0.0f;
    }
    return true;
}

bool Store(double value, float& out) noexcept
{
    out = static_cast<float>(value) + 0.0f;
    return std::isfinite(out);
}

AffineTransform ToTransform(const aiMatrix4x4& m) noexcept
{
    const auto row = [](float a, float b, float c, float d) {
        return std::array<double, 4>{static_cast<double>(a), static_cast<double>(b), static_cast<double>(c),
                                     static_cast<double>(d)};
    };
    return AffineTransform(std::array<std::array<double, 4>, 3>{
        row(m.a1, m.a2, m.a3, m.a4), row(m.b1, m.b2, m.b3, m.b4), row(m.c1, m.c2, m.c3, m.c4)});
}

// Appends the three corners of a face. False if a value is not finite.
bool AppendTriangle(const aiMesh& mesh, const aiFace& face, const AffineTransform& transform,
                    std::vector<ImportedCorner>& corners)
{
    const bool mirrored = transform.IsMirrored();
    // Reversing the winding of a mirrored instance keeps front faces counterclockwise.
    const unsigned int order[3] = {0, mirrored ? 2u : 1u, mirrored ? 1u : 2u};

    ImportedCorner triangle[3];
    Vector points[3];
    for (int i = 0; i < 3; ++i)
    {
        const unsigned int vertex = face.mIndices[order[i]];
        ImportedCorner& corner = triangle[i];
        points[i] = transform.TransformPoint(ToVector(mesh.mVertices[vertex]));
        for (int c = 0; c < 3; ++c)
        {
            if (!Store(points[i][static_cast<std::size_t>(c)], corner.position[c]))
            {
                return false;
            }
        }
        // Assimp counts V from the bottom, for glTF too; the engine from the top.
        if (mesh.HasTextureCoords(0) &&
            !(Store(static_cast<double>(mesh.mTextureCoords[0][vertex].x), corner.texCoord[0]) &&
              Store(static_cast<double>(1.0f - mesh.mTextureCoords[0][vertex].y), corner.texCoord[1])))
        {
            return false;
        }
        if (mesh.HasTextureCoords(1) &&
            !(Store(static_cast<double>(mesh.mTextureCoords[1][vertex].x), corner.texCoord1[0]) &&
              Store(static_cast<double>(1.0f - mesh.mTextureCoords[1][vertex].y), corner.texCoord1[1])))
        {
            return false;
        }
        if (mesh.HasVertexColors(0))
        {
            const aiColor4D& color = mesh.mColors[0][vertex];
            if (!(Store(static_cast<double>(color.r), corner.color[0]) &&
                  Store(static_cast<double>(color.g), corner.color[1]) &&
                  Store(static_cast<double>(color.b), corner.color[2]) &&
                  Store(static_cast<double>(color.a), corner.color[3])))
            {
                return false;
            }
        }
    }

    const Vector edge1 = {points[1][0] - points[0][0], points[1][1] - points[0][1], points[1][2] - points[0][2]};
    const Vector edge2 = {points[2][0] - points[0][0], points[2][1] - points[0][1], points[2][2] - points[0][2]};
    float faceNormal[3] = {0.0f, 0.0f, 1.0f};
    Normalize(Cross(edge1, edge2), faceNormal); // A triangle without area is removed later.

    for (int i = 0; i < 3; ++i)
    {
        const unsigned int vertex = face.mIndices[order[i]];
        ImportedCorner& corner = triangle[i];
        const bool hasNormal =
            mesh.HasNormals() &&
            Normalize(transform.TransformNormal(ToVector(mesh.mNormals[vertex])), corner.normal);
        if (!hasNormal)
        {
            std::copy(faceNormal, faceNormal + 3, corner.normal);
        }
        // glTF: without normals, the tangents of the file are ignored.
        if (hasNormal && mesh.HasTangentsAndBitangents() &&
            Normalize(transform.TransformVector(ToVector(mesh.mTangents[vertex])), corner.tangent))
        {
            const Vector bitangent = Cross(ToVector(mesh.mNormals[vertex]), ToVector(mesh.mTangents[vertex]));
            const float handedness = Dot(bitangent, ToVector(mesh.mBitangents[vertex])) < 0.0 ? -1.0f : 1.0f;
            // A mirror also turns the frame: cross(Mn, Mt) is -M cross(n, t).
            corner.handedness = mirrored ? -handedness : handedness;
            corner.hasTangent = true;
        }
    }
    corners.insert(corners.end(), triangle, triangle + 3);
    return true;
}

} // namespace

std::optional<ImportedModel> SceneImporter::Import(const std::filesystem::path& sourceRoot, const SourceFile& source,
                                                   const CookSettings& settings, CookReport& report)
{
    const auto relative = core::Paths::FromUtf8(source.relativePath);
    if (!relative)
    {
        report.AddError("the path is not valid UTF-8");
        return std::nullopt;
    }
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(sourceRoot / *relative, error);
    if (error || size > settings.maxSourceBytes)
    {
        report.AddError(error ? "cannot read the file" : "the file is larger than sys.Cooker.MaxSourceFileMB");
        return std::nullopt;
    }
    auto data = core::FileSystem::ReadBinary(sourceRoot / *relative);
    if (!data)
    {
        report.AddError("cannot read the file");
        return std::nullopt;
    }
    if (source.format == SourceFormat::Glb)
    {
        std::string reason;
        if (!GlbValidator::Validate(*data, reason))
        {
            report.AddError(reason);
            return std::nullopt;
        }
    }

    const CookInput main{{}, data->size(), core::Fnv1a64::Hash(std::span<const std::byte>(*data))};
    Assimp::Importer importer;
    // Owned by the importer.
    auto* files = new SandboxIOSystem(sourceRoot, source.relativePath, std::move(*data), settings.maxSourceBytes);
    importer.SetIOHandler(files);
    const aiScene* scene =
        importer.ReadFile(source.relativePath.c_str(), aiProcess_Triangulate | aiProcess_ValidateDataStructure);
    for (const std::string& path : files->GetRefused())
    {
        report.AddError("refers to \"" + path + "\", which is outside the source directory, too large or unreadable");
    }
    for (const std::string& path : files->GetMissing())
    {
        report.AddWarning("refers to \"" + path + "\", which does not exist");
    }
    if (!files->GetRefused().empty())
    {
        return std::nullopt;
    }
    if (scene == nullptr || scene->mRootNode == nullptr || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) != 0)
    {
        report.AddError(std::string("Assimp cannot read it: ") + importer.GetErrorString());
        return std::nullopt;
    }

    ImportedModel model;
    model.inputs = files->GetRead();
    std::sort(model.inputs.begin(), model.inputs.end(), [](const CookInput& a, const CookInput& b) {
        return a.path < b.path;
    });
    model.inputs.erase(std::unique(model.inputs.begin(), model.inputs.end()), model.inputs.end());
    model.inputs.insert(model.inputs.begin(), main);
    std::map<unsigned int, std::vector<ImportedCorner>> parts; // By material, in the order of the source.
    std::uint64_t triangleCount = 0;
    std::size_t nodeCount = 0;
    bool skippedPrimitives = false;
    bool skippedFlat = false;
    bool skinned = false;
    bool morphed = false;

    std::vector<std::pair<const aiNode*, AffineTransform>> pending;
    pending.emplace_back(scene->mRootNode, AffineTransform());
    while (!pending.empty())
    {
        const auto [node, parent] = pending.back();
        pending.pop_back();
        if (++nodeCount > kMaxNodeInstances)
        {
            report.AddError("the model has too many nodes");
            return std::nullopt;
        }
        const AffineTransform world = parent.Combine(ToTransform(node->mTransformation));
        for (unsigned int i = node->mNumChildren; i > 0; --i)
        {
            pending.emplace_back(node->mChildren[i - 1], world);
        }
        for (unsigned int m = 0; m < node->mNumMeshes; ++m)
        {
            const aiMesh& mesh = *scene->mMeshes[node->mMeshes[m]];
            // glTF: a skinned mesh ignores the transform of its node. Cooked in its bind pose.
            const AffineTransform transform =
                mesh.HasBones() && source.format == SourceFormat::Glb ? AffineTransform() : world;
            skinned = skinned || mesh.HasBones();
            morphed = morphed || mesh.mNumAnimMeshes != 0;
            const double determinant = transform.Determinant();
            if (determinant == 0.0 || !std::isfinite(determinant))
            {
                skippedFlat = true;
                continue;
            }
            triangleCount += mesh.mNumFaces;
            if (triangleCount > settings.maxTriangles)
            {
                report.AddError("the model has more triangles than sys.Cooker.Mesh.MaxTriangles");
                return std::nullopt;
            }
            model.hasTexCoords1 = model.hasTexCoords1 || mesh.HasTextureCoords(1);
            model.hasColors = model.hasColors || mesh.HasVertexColors(0);
            std::vector<ImportedCorner>& corners = parts[mesh.mMaterialIndex];
            for (unsigned int f = 0; f < mesh.mNumFaces; ++f)
            {
                const aiFace& face = mesh.mFaces[f];
                if (face.mNumIndices != 3 || face.mIndices[0] >= mesh.mNumVertices ||
                    face.mIndices[1] >= mesh.mNumVertices || face.mIndices[2] >= mesh.mNumVertices)
                {
                    skippedPrimitives = true;
                    continue;
                }
                if (!AppendTriangle(mesh, face, transform, corners))
                {
                    report.AddError("a position, texture coordinate or color is not a finite number");
                    return std::nullopt;
                }
            }
        }
    }

    // Of each material, among those with its name.
    std::vector<std::uint32_t> occurrences(scene->mNumMaterials, 0);
    std::map<std::string, std::uint32_t> names;
    for (unsigned int i = 0; i < scene->mNumMaterials; ++i)
    {
        aiString name;
        scene->mMaterials[i]->Get(AI_MATKEY_NAME, name);
        occurrences[i] = names[name.C_Str()]++;
    }

    for (auto& [materialIndex, corners] : parts)
    {
        if (corners.empty())
        {
            continue;
        }
        ImportedPart part;
        part.corners = std::move(corners);
        if (materialIndex < scene->mNumMaterials)
        {
            const aiMaterial& material = *scene->mMaterials[materialIndex];
            // The material that Assimp adds for what has none: the last one of a glTF.
            aiString name;
            const bool isDefault =
                source.format == SourceFormat::Glb
                    ? materialIndex + 1 == scene->mNumMaterials
                    : material.Get(AI_MATKEY_NAME, name) == aiReturn_SUCCESS &&
                          std::string_view(name.C_Str()) == AI_DEFAULT_MATERIAL_NAME;
            if (!isDefault)
            {
                part.material = MaterialImporter::Import(material, materialIndex, source.format, report);
                if (!part.material)
                {
                    return std::nullopt;
                }
                part.key.name = part.material->name;
                part.key.occurrence = occurrences[materialIndex];
            }
        }
        model.parts.push_back(std::move(part));
    }

    if (skippedPrimitives)
    {
        report.AddWarning("points, lines and degenerate polygons are not cooked");
    }
    if (skippedFlat)
    {
        report.AddWarning("meshes of nodes with zero scale are not cooked");
    }
    if (skinned)
    {
        report.AddWarning("skinning is not cooked yet: the mesh is left in its bind pose");
    }
    if (morphed)
    {
        report.AddWarning("morph targets are not cooked yet");
    }
    for (const ImportedPart& part : model.parts)
    {
        if (!part.material)
        {
            continue;
        }
        for (const ImportedTexture& texture : part.material->textures)
        {
            if (!texture.reference.starts_with('*') ||
                std::any_of(model.embedded.begin(), model.embedded.end(),
                            [&texture](const EmbeddedImage& image) { return image.reference == texture.reference; }))
            {
                continue;
            }
            const aiTexture* texels = scene->GetEmbeddedTexture(texture.reference.c_str());
            // mHeight 0: the bytes of an image file, mWidth of them.
            if (texels == nullptr || texels->mHeight != 0 || texels->mWidth == 0)
            {
                report.AddError("an embedded texture cannot be read");
                return std::nullopt;
            }
            const auto* bytes = reinterpret_cast<const std::byte*>(texels->pcData);
            model.embedded.push_back(
                {texture.reference, std::string(texels->mFilename.C_Str()), {bytes, bytes + texels->mWidth}});
        }
    }
    if (model.parts.empty())
    {
        report.AddError("the model has no triangles");
        return std::nullopt;
    }
    return model;
}

} // namespace reality::cooker
