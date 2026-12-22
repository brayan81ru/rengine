#ifndef REALITY_CULLING_COUNTERS_HLSLI
#define REALITY_CULLING_COUNTERS_HLSLI

// ShaderTypes/CullingCounters.h, where each field is explained: the build fails if their layouts differ.
struct CullingCounters
{
    uint instances;
    uint frustumCulledInstances;
    uint occludedInstances;
    uint visibleInstances;
    uint clusters;
    uint culledClusters;
    uint occludedClusters;
    uint visibleClusters;
    uint triangles;
    uint droppedItems;
    uint reserved0;
    uint reserved1;
};

#endif // REALITY_CULLING_COUNTERS_HLSLI
