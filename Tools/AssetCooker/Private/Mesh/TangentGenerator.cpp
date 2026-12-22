#include <Mesh/TangentGenerator.h>

#include <mikktspace.h>

#include <vector>

namespace reality::cooker
{

namespace
{

using Corners = std::vector<ImportedCorner*>;

ImportedCorner& Get(const SMikkTSpaceContext* context, int face, int vertex)
{
    const Corners& corners = *static_cast<const Corners*>(context->m_pUserData);
    return *corners[static_cast<std::size_t>(face) * 3 + static_cast<std::size_t>(vertex)];
}

int GetNumFaces(const SMikkTSpaceContext* context)
{
    return static_cast<int>(static_cast<const Corners*>(context->m_pUserData)->size() / 3);
}

int GetNumVerticesOfFace(const SMikkTSpaceContext*, int)
{
    return 3;
}

void GetPosition(const SMikkTSpaceContext* context, float out[], int face, int vertex)
{
    const ImportedCorner& corner = Get(context, face, vertex);
    out[0] = corner.position[0];
    out[1] = corner.position[1];
    out[2] = corner.position[2];
}

void GetNormal(const SMikkTSpaceContext* context, float out[], int face, int vertex)
{
    const ImportedCorner& corner = Get(context, face, vertex);
    out[0] = corner.normal[0];
    out[1] = corner.normal[1];
    out[2] = corner.normal[2];
}

void GetTexCoord(const SMikkTSpaceContext* context, float out[], int face, int vertex)
{
    // V up, so that the bitangent points where +Y of a glTF normal map does.
    const ImportedCorner& corner = Get(context, face, vertex);
    out[0] = corner.texCoord[0];
    out[1] = 1.0f - corner.texCoord[1];
}

void SetTSpaceBasic(const SMikkTSpaceContext* context, const float tangent[], float sign, int face, int vertex)
{
    ImportedCorner& corner = Get(context, face, vertex);
    corner.tangent[0] = tangent[0] + 0.0f;
    corner.tangent[1] = tangent[1] + 0.0f;
    corner.tangent[2] = tangent[2] + 0.0f;
    corner.handedness = sign < 0.0f ? -1.0f : 1.0f;
}

} // namespace

// MikkTSpace calls acos, whose last bit depends on the platform, but casts the result to float, which
// absorbs that difference: the determinism test compares the bytes across platforms.
bool TangentGenerator::Generate(ImportedModel& model)
{
    Corners corners;
    for (ImportedPart& part : model.parts)
    {
        for (std::size_t i = 0; i + 2 < part.corners.size(); i += 3)
        {
            if (!part.corners[i].hasTangent || !part.corners[i + 1].hasTangent || !part.corners[i + 2].hasTangent)
            {
                corners.insert(corners.end(), {&part.corners[i], &part.corners[i + 1], &part.corners[i + 2]});
            }
        }
    }
    if (corners.empty())
    {
        return true;
    }

    SMikkTSpaceInterface callbacks = {};
    callbacks.m_getNumFaces = GetNumFaces;
    callbacks.m_getNumVerticesOfFace = GetNumVerticesOfFace;
    callbacks.m_getPosition = GetPosition;
    callbacks.m_getNormal = GetNormal;
    callbacks.m_getTexCoord = GetTexCoord;
    callbacks.m_setTSpaceBasic = SetTSpaceBasic;

    SMikkTSpaceContext context = {};
    context.m_pInterface = &callbacks;
    context.m_pUserData = &corners;
    return genTangSpaceDefault(&context) != 0;
}

} // namespace reality::cooker
