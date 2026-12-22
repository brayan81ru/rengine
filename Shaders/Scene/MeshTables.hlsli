// The tables of renderer::MeshTables.
#ifndef REALITY_SCENE_MESH_TABLES_HLSLI
#define REALITY_SCENE_MESH_TABLES_HLSLI

// ShaderTypes/GpuMeshData.h, where each field is explained: the build fails if their layouts differ.
struct GpuMeshData
{
    uint firstLod;
    uint lodCount;
    uint firstNode;
    uint clusterBuffer;
};

static const uint MESH_NO_CLUSTERS = 0xFFFFFFFF; // GpuMeshData::kNoClusters.

// ShaderTypes/GpuLodData.h.
struct GpuLodData
{
    uint vertexBuffer;
    uint attributesOffset;
    uint texCoords1Offset;
    uint colorsOffset;
    float error;
    uint firstSubmesh;
    uint submeshCount;
    uint reserved0;
};

static const uint LOD_NO_STREAM = 0xFFFFFFFF; // GpuLodData::kNoStream.

#endif // REALITY_SCENE_MESH_TABLES_HLSLI
