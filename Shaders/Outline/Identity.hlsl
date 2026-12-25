// Which object each pixel of the selection is: renderer::OutlinePass. It draws with the vertex shaders of the meshes and
// the depth of the selection, tested Equal, so it needs nothing of the material.
#include "Scene/MeshVertex.hlsli"

uint2 mainPS(MeshVaryings input) : SV_Target0
{
    // Never true. It keeps the material as an input: otherwise the validation layer warns, in every pipeline of this
    // pass, of an integer output of the vertex shader that nothing reads.
    if (input.position.x < 0.0)
    {
        return input.material;
    }
    return input.identity;
}
