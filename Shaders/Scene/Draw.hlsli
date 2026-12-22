#ifndef REALITY_SCENE_DRAW_HLSLI
#define REALITY_SCENE_DRAW_HLSLI

// ShaderTypes/VisibleDraw.h, where each field is explained: the build fails if their layouts differ.
struct VisibleDraw
{
    uint instance;
    uint material;
    uint lod;
};

// ShaderTypes/DrawListConstants.h.
struct DrawListConstants
{
    uint bucket;
};

#endif // REALITY_SCENE_DRAW_HLSLI
