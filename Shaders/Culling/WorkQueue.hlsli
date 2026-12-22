#ifndef REALITY_CULLING_WORK_QUEUE_HLSLI
#define REALITY_CULLING_WORK_QUEUE_HLSLI

// ShaderTypes/WorkQueueHeader.h, where it is explained: the build fails if their layouts differ.
struct WorkQueueHeader
{
    uint groupsX;
    uint groupsY;
    uint groupsZ;
    uint itemCount; // It may exceed the capacity: whoever reads limits it.
};

static const uint WORK_QUEUE_GROUP_SIZE = 64; // WorkQueueHeader::kGroupSize.

// Takes a place and, if it fits, asks for the group of threads that will read it. False if it does not fit: whoever adds
// must not write it.
bool AddToWorkQueue(RWStructuredBuffer<WorkQueueHeader> header, uint capacity, out uint place)
{
    InterlockedAdd(header[0].itemCount, 1u, place);
    if (place >= capacity)
    {
        return false;
    }
    InterlockedMax(header[0].groupsX, place / WORK_QUEUE_GROUP_SIZE + 1);
    return true;
}

#endif // REALITY_CULLING_WORK_QUEUE_HLSLI
