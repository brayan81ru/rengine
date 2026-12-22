#ifndef REALITY_SCENE_DRAW_HLSLI
#define REALITY_SCENE_DRAW_HLSLI

// ShaderTypes/DrawConstants.h: the build fails if their layouts differ.
struct DrawConstants
{
    uint instanceIndex;
    uint materialIndex;
};

#endif // REALITY_SCENE_DRAW_HLSLI
