#include <Import/GlbValidator.h>

#include <rapidjson/document.h>

#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

namespace reality::cooker
{

namespace
{

using Value = rapidjson::Value;

constexpr std::uint32_t kMagic = 0x46546C67; // "glTF"
constexpr std::uint32_t kJsonChunk = 0x4E4F534A; // "JSON"
constexpr std::uint32_t kBinChunk = 0x004E4942; // "BIN\0"
constexpr int kMaxJsonDepth = 64;
constexpr std::size_t kMaxNodeDepth = 256;

std::uint32_t ReadU32(std::span<const std::byte> data, std::size_t offset) noexcept
{
    std::uint32_t value = 0;
    std::memcpy(&value, data.data() + offset, sizeof(value));
    return value;
}

// The member of an object, or nullptr.
const Value* Member(const Value& object, const char* name)
{
    if (!object.IsObject())
    {
        return nullptr;
    }
    const auto found = object.FindMember(name);
    return found != object.MemberEnd() ? &found->value : nullptr;
}

// False if the member is there and is not an unsigned integer. Without it, value keeps its default.
bool ReadUint(const Value& object, const char* name, std::uint64_t& value)
{
    const Value* member = Member(object, name);
    if (member == nullptr)
    {
        return true;
    }
    if (!member->IsUint64())
    {
        return false;
    }
    value = member->GetUint64();
    return true;
}

// The array of a top-level member; empty if it is missing. nullptr if it is not an array of objects.
const Value* Objects(const Value& root, const char* name)
{
    static const Value kEmpty(rapidjson::kArrayType);
    const Value* member = Member(root, name);
    if (member == nullptr)
    {
        return &kEmpty;
    }
    if (!member->IsArray())
    {
        return nullptr;
    }
    for (const Value& element : member->GetArray())
    {
        if (!element.IsObject())
        {
            return nullptr;
        }
    }
    return member;
}

bool IsTooDeep(std::string_view json) noexcept
{
    int depth = 0;
    bool inString = false;
    for (std::size_t i = 0; i < json.size(); ++i)
    {
        const char c = json[i];
        if (inString)
        {
            i += c == '\\' ? 1 : 0;
            inString = c != '"';
        }
        else if (c == '"')
        {
            inString = true;
        }
        else if (c == '{' || c == '[')
        {
            if (++depth > kMaxJsonDepth)
            {
                return true;
            }
        }
        else if (c == '}' || c == ']')
        {
            --depth;
        }
    }
    return false;
}

struct View
{
    std::uint64_t offset = 0;
    std::uint64_t length = 0;
    std::uint64_t stride = 0;
};

struct Accessor
{
    std::uint64_t offset = 0; // In the BIN chunk.
    std::uint64_t count = 0;
    std::uint64_t stride = 0;
    std::uint64_t componentType = 0;
    std::uint64_t components = 0;
};

std::uint64_t ComponentSize(std::uint64_t type) noexcept
{
    switch (type)
    {
    case 5120: // BYTE
    case 5121: // UNSIGNED_BYTE
        return 1;
    case 5122: // SHORT
    case 5123: // UNSIGNED_SHORT
        return 2;
    case 5125: // UNSIGNED_INT
    case 5126: // FLOAT
        return 4;
    default:
        return 0;
    }
}

std::uint64_t ComponentCount(std::string_view type) noexcept
{
    if (type == "SCALAR")
    {
        return 1;
    }
    if (type == "VEC2")
    {
        return 2;
    }
    if (type == "VEC3")
    {
        return 3;
    }
    if (type == "VEC4" || type == "MAT2")
    {
        return 4;
    }
    if (type == "MAT3")
    {
        return 9;
    }
    return type == "MAT4" ? 16 : 0;
}

bool CheckExtensions(const Value& root, std::string& error)
{
    const Value* required = Member(root, "extensionsRequired");
    if (required == nullptr)
    {
        return true;
    }
    if (!required->IsArray())
    {
        error = "extensionsRequired is not an array";
        return false;
    }
    // Extensions that only change materials, which keep a meaning without them.
    constexpr std::string_view kSupported[] = {"KHR_materials_emissive_strength", "KHR_materials_unlit",
                                               "KHR_texture_transform"};
    for (const Value& name : required->GetArray())
    {
        bool supported = false;
        for (const std::string_view candidate : kSupported)
        {
            supported = supported || (name.IsString() && candidate == name.GetString());
        }
        if (!supported)
        {
            error = "requires an unsupported extension";
            if (name.IsString())
            {
                error += std::string(": ") + name.GetString();
            }
            return false;
        }
    }
    return true;
}

bool CheckViews(const Value& root, std::uint64_t binSize, std::vector<View>& views, std::string& error)
{
    const Value* buffers = Objects(root, "buffers");
    const Value* bufferViews = Objects(root, "bufferViews");
    if (buffers == nullptr || bufferViews == nullptr || buffers->Size() > 1)
    {
        error = "buffers or bufferViews are malformed, or there is more than one buffer";
        return false;
    }
    std::uint64_t bufferSize = 0;
    if (buffers->Size() == 1)
    {
        const Value& buffer = (*buffers)[0];
        if (Member(buffer, "uri") != nullptr)
        {
            error = "external and data URI buffers are not supported: use the binary chunk";
            return false;
        }
        if (!ReadUint(buffer, "byteLength", bufferSize) || bufferSize > binSize)
        {
            error = "the buffer is larger than the binary chunk";
            return false;
        }
    }
    for (const Value& object : bufferViews->GetArray())
    {
        View view;
        std::uint64_t buffer = 0;
        if (!ReadUint(object, "buffer", buffer) || !ReadUint(object, "byteOffset", view.offset) ||
            !ReadUint(object, "byteLength", view.length) || !ReadUint(object, "byteStride", view.stride) ||
            buffer != 0 || view.offset > bufferSize || view.length > bufferSize - view.offset || view.stride > 252)
        {
            error = "a bufferView is outside its buffer";
            return false;
        }
        views.push_back(view);
    }
    return true;
}

bool CheckAccessors(const Value& root, const std::vector<View>& views, std::vector<Accessor>& accessors,
                    std::string& error)
{
    const Value* objects = Objects(root, "accessors");
    if (objects == nullptr)
    {
        error = "accessors are malformed";
        return false;
    }
    for (const Value& object : objects->GetArray())
    {
        if (Member(object, "sparse") != nullptr)
        {
            error = "sparse accessors are not supported";
            return false;
        }
        Accessor accessor;
        std::uint64_t view = views.size();
        std::uint64_t offset = 0;
        const Value* type = Member(object, "type");
        if (!ReadUint(object, "bufferView", view) || !ReadUint(object, "byteOffset", offset) ||
            !ReadUint(object, "count", accessor.count) ||
            !ReadUint(object, "componentType", accessor.componentType) || type == nullptr || !type->IsString())
        {
            error = "an accessor is malformed";
            return false;
        }
        accessor.components = ComponentCount(type->GetString());
        const std::uint64_t element = accessor.components * ComponentSize(accessor.componentType);
        if (view >= views.size() || element == 0 || accessor.count == 0)
        {
            error = "an accessor has no bufferView, no elements or an unknown type";
            return false;
        }
        const View& source = views[static_cast<std::size_t>(view)];
        accessor.stride = source.stride != 0 ? source.stride : element;
        // Divisions, so that nothing overflows.
        if (accessor.stride < element || offset > source.length || element > source.length - offset ||
            accessor.count - 1 > (source.length - offset - element) / accessor.stride)
        {
            error = "an accessor is outside its bufferView";
            return false;
        }
        accessor.offset = source.offset + offset;
        accessors.push_back(accessor);
    }
    return true;
}

bool CheckPrimitive(const Value& primitive, const std::vector<Accessor>& accessors, std::uint64_t materialCount,
                    std::span<const std::byte> bin, std::string& error)
{
    std::uint64_t mode = 4;
    std::uint64_t material = 0;
    if (!ReadUint(primitive, "mode", mode) || mode < 4 || mode > 6)
    {
        error = "only triangle primitives are supported";
        return false;
    }
    if (!ReadUint(primitive, "material", material) ||
        (Member(primitive, "material") != nullptr && material >= materialCount))
    {
        error = "a primitive uses a material that does not exist";
        return false;
    }
    const Value* attributes = Member(primitive, "attributes");
    const Value* position = attributes != nullptr ? Member(*attributes, "POSITION") : nullptr;
    if (position == nullptr || !position->IsUint64() || position->GetUint64() >= accessors.size())
    {
        error = "a primitive has no POSITION accessor";
        return false;
    }
    const std::uint64_t vertexCount = accessors[static_cast<std::size_t>(position->GetUint64())].count;
    for (const auto& attribute : attributes->GetObject())
    {
        if (!attribute.value.IsUint64() || attribute.value.GetUint64() >= accessors.size() ||
            accessors[static_cast<std::size_t>(attribute.value.GetUint64())].count != vertexCount)
        {
            error = "the attributes of a primitive do not have the same number of elements";
            return false;
        }
    }

    std::uint64_t count = vertexCount;
    if (const Value* indices = Member(primitive, "indices"))
    {
        if (!indices->IsUint64() || indices->GetUint64() >= accessors.size())
        {
            error = "a primitive uses an index accessor that does not exist";
            return false;
        }
        const Accessor& accessor = accessors[static_cast<std::size_t>(indices->GetUint64())];
        const std::uint64_t type = accessor.componentType;
        if (accessor.components != 1 || (type != 5121 && type != 5123 && type != 5125))
        {
            error = "indices must be unsigned integers";
            return false;
        }
        count = accessor.count;
        for (std::uint64_t i = 0; i < count; ++i)
        {
            std::uint32_t index = 0; // Little-endian: the low bytes of it.
            std::memcpy(&index, bin.data() + static_cast<std::size_t>(accessor.offset + i * accessor.stride),
                        static_cast<std::size_t>(ComponentSize(type)));
            if (index >= vertexCount)
            {
                error = "an index is out of range";
                return false;
            }
        }
    }
    if (count < 3 || (mode == 4 && count % 3 != 0))
    {
        error = "the number of vertices of a primitive does not make triangles";
        return false;
    }
    return true;
}

bool CheckMeshes(const Value& root, const std::vector<Accessor>& accessors, std::span<const std::byte> bin,
                 std::string& error)
{
    const Value* meshes = Objects(root, "meshes");
    const Value* materials = Objects(root, "materials");
    if (meshes == nullptr || materials == nullptr)
    {
        error = "meshes or materials are malformed";
        return false;
    }
    for (const Value& mesh : meshes->GetArray())
    {
        const Value* primitives = Objects(mesh, "primitives");
        if (primitives == nullptr)
        {
            error = "primitives are malformed";
            return false;
        }
        for (const Value& primitive : primitives->GetArray())
        {
            if (!CheckPrimitive(primitive, accessors, materials->Size(), bin, error))
            {
                return false;
            }
        }
    }
    return true;
}

// Every "somethingTexture" of a material, at any depth of its members and extensions, names a texture.
bool CheckTextureInfos(const Value& value, std::uint64_t textureCount, int depth)
{
    if (depth > kMaxJsonDepth || !value.IsObject())
    {
        return true;
    }
    for (const auto& member : value.GetObject())
    {
        const std::string_view name(member.name.GetString(), member.name.GetStringLength());
        if (name.ends_with("Texture"))
        {
            std::uint64_t index = textureCount;
            if (!member.value.IsObject() || !ReadUint(member.value, "index", index) || index >= textureCount)
            {
                return false;
            }
        }
        else if (!CheckTextureInfos(member.value, textureCount, depth + 1))
        {
            return false;
        }
    }
    return true;
}

bool CheckImages(const Value& root, std::size_t viewCount, std::string& error)
{
    const Value* images = Objects(root, "images");
    const Value* textures = Objects(root, "textures");
    const Value* samplers = Objects(root, "samplers");
    const Value* materials = Objects(root, "materials");
    if (images == nullptr || textures == nullptr || samplers == nullptr || materials == nullptr)
    {
        error = "images, textures, samplers or materials are malformed";
        return false;
    }
    for (const Value& image : images->GetArray())
    {
        std::uint64_t view = 0;
        const Value* uri = Member(image, "uri");
        const bool hasView = Member(image, "bufferView") != nullptr;
        if (!ReadUint(image, "bufferView", view) || (hasView ? view >= viewCount : uri == nullptr || !uri->IsString()))
        {
            error = "an image has neither a valid bufferView nor a uri";
            return false;
        }
    }
    for (const Value& texture : textures->GetArray())
    {
        std::uint64_t source = 0;
        std::uint64_t sampler = 0;
        if (!ReadUint(texture, "source", source) || !ReadUint(texture, "sampler", sampler) ||
            (Member(texture, "source") != nullptr && source >= images->Size()) ||
            (Member(texture, "sampler") != nullptr && sampler >= samplers->Size()))
        {
            error = "a texture uses an image or a sampler that does not exist";
            return false;
        }
    }
    for (const Value& material : materials->GetArray())
    {
        if (!CheckTextureInfos(material, textures->Size(), 0))
        {
            error = "a material uses a texture that does not exist";
            return false;
        }
    }
    return true;
}

// The nodes must form trees: Assimp walks them recursively.
bool CheckNodes(const Value& root, std::string& error)
{
    const Value* nodes = Objects(root, "nodes");
    const Value* meshes = Objects(root, "meshes");
    if (nodes == nullptr || meshes == nullptr)
    {
        error = "nodes are malformed";
        return false;
    }
    const std::size_t count = nodes->Size();
    std::vector<std::size_t> parents(count, count); // count: no parent.
    for (std::size_t i = 0; i < count; ++i)
    {
        const Value& node = (*nodes)[static_cast<rapidjson::SizeType>(i)];
        std::uint64_t mesh = 0;
        if (!ReadUint(node, "mesh", mesh) || (Member(node, "mesh") != nullptr && mesh >= meshes->Size()))
        {
            error = "a node uses a mesh that does not exist";
            return false;
        }
        const Value* children = Member(node, "children");
        if (children == nullptr)
        {
            continue;
        }
        if (!children->IsArray())
        {
            error = "the children of a node are not an array";
            return false;
        }
        for (const Value& child : children->GetArray())
        {
            if (!child.IsUint64() || child.GetUint64() >= count || parents[static_cast<std::size_t>(child.GetUint64())] != count)
            {
                error = "a node has a child that does not exist or that has two parents";
                return false;
            }
            parents[static_cast<std::size_t>(child.GetUint64())] = i;
        }
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        std::size_t depth = 0;
        for (std::size_t node = parents[i]; node != count; node = parents[node])
        {
            if (++depth > kMaxNodeDepth)
            {
                error = "the node tree has a cycle or is too deep";
                return false;
            }
        }
    }
    const Value* scenes = Objects(root, "scenes");
    if (scenes == nullptr)
    {
        error = "scenes are malformed";
        return false;
    }
    for (const Value& scene : scenes->GetArray())
    {
        const Value* roots = Member(scene, "nodes");
        if (roots == nullptr)
        {
            continue;
        }
        if (!roots->IsArray())
        {
            error = "the nodes of a scene are not an array";
            return false;
        }
        for (const Value& node : roots->GetArray())
        {
            // A root with a parent would let a node appear twice, or close a cycle.
            if (!node.IsUint64() || node.GetUint64() >= count || parents[static_cast<std::size_t>(node.GetUint64())] != count)
            {
                error = "a scene names a node that does not exist or is not a root";
                return false;
            }
        }
    }
    return true;
}

} // namespace

bool GlbValidator::Validate(std::span<const std::byte> file, std::string& error)
{
    if (file.size() < 20 || ReadU32(file, 0) != kMagic)
    {
        error = "not a GLB file";
        return false;
    }
    if (ReadU32(file, 4) != 2)
    {
        error = "only version 2 of glTF is supported";
        return false;
    }
    if (ReadU32(file, 8) != file.size())
    {
        error = "the length in the header is not the size of the file: it is truncated or has extra data";
        return false;
    }

    std::span<const std::byte> json;
    std::span<const std::byte> bin;
    std::size_t offset = 12;
    for (int chunk = 0; offset < file.size(); ++chunk)
    {
        if (file.size() - offset < 8 || ReadU32(file, offset) > file.size() - offset - 8)
        {
            error = "a chunk is larger than the file";
            return false;
        }
        const std::size_t length = ReadU32(file, offset);
        const std::uint32_t type = ReadU32(file, offset + 4);
        if (chunk == 0 && type == kJsonChunk)
        {
            json = file.subspan(offset + 8, length);
        }
        else if (chunk == 1 && type == kBinChunk)
        {
            bin = file.subspan(offset + 8, length);
        }
        offset += 8 + length;
    }

    const std::string_view text(reinterpret_cast<const char*>(json.data()), json.size());
    if (text.empty() || IsTooDeep(text))
    {
        error = "the JSON chunk is missing or nested too deeply";
        return false;
    }
    rapidjson::Document document;
    document.Parse<rapidjson::kParseIterativeFlag>(text.data(), text.size());
    if (document.HasParseError() || !document.IsObject())
    {
        error = "the JSON chunk is not valid JSON";
        return false;
    }

    std::vector<View> views;
    std::vector<Accessor> accessors;
    return CheckExtensions(document, error) && CheckViews(document, bin.size(), views, error) &&
           CheckAccessors(document, views, accessors, error) && CheckMeshes(document, accessors, bin, error) &&
           CheckImages(document, views.size(), error) && CheckNodes(document, error);
}

} // namespace reality::cooker
