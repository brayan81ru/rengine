reality_compile_shader(SOURCE Test/BuildTest.hlsl PROFILE cs_6_6 ENTRY main)
reality_compile_shader(SOURCE Test/BindlessTest.hlsl PROFILE cs_6_6 ENTRY main)
reality_compile_shader(SOURCE Test/RdgTest.hlsl PROFILE cs_6_6 ENTRY WriteCS)
reality_compile_shader(SOURCE Test/RdgTest.hlsl PROFILE cs_6_6 ENTRY IncrementCS)
reality_compile_shader(SOURCE Test/RdgTest.hlsl PROFILE vs_6_6 ENTRY FullscreenVS)
reality_compile_shader(SOURCE Test/RdgTest.hlsl PROFILE ps_6_6 ENTRY CompositePS)
reality_compile_shader(SOURCE Test/RdgTest.hlsl PROFILE ps_6_6 ENTRY SolidPS)
reality_compile_shader(SOURCE Test/RdgTest.hlsl PROFILE ps_6_6 ENTRY SamplePS)
# Core_PBR against Filament, in the tests of the renderer.
reality_compile_shader(SOURCE Test/CorePbrTest.hlsl PROFILE cs_6_6 ENTRY mainCS)
# For the tests of the shader library: vertex inputs and two permutations.
reality_compile_shader(SOURCE Test/PermutationTest.hlsl PROFILE vs_6_6 ENTRY mainVS
    DEFINES TINT=0 SCALE=1)
reality_compile_shader(SOURCE Test/PermutationTest.hlsl PROFILE vs_6_6 ENTRY mainVS
    DEFINES TINT=1 SCALE=2)
reality_compile_shader(SOURCE Sandbox/Quad.hlsl PROFILE vs_6_6 ENTRY mainVS)
reality_compile_shader(SOURCE Sandbox/Quad.hlsl PROFILE ps_6_6 ENTRY mainPS)
reality_compile_shader(SOURCE GBuffer/Mesh.hlsl PROFILE vs_6_6 ENTRY mainVS)
reality_compile_shader(SOURCE GBuffer/Mesh.hlsl PROFILE ps_6_6 ENTRY maskedPS)
reality_compile_shader(SOURCE GBuffer/Mesh.hlsl PROFILE ps_6_6 ENTRY gbufferPS)
reality_compile_shader(SOURCE GBuffer/DebugView.hlsl PROFILE vs_6_6 ENTRY mainVS)
reality_compile_shader(SOURCE GBuffer/DebugView.hlsl PROFILE ps_6_6 ENTRY mainPS)
reality_compile_shader(SOURCE Environment/DfgLut.hlsl PROFILE cs_6_6 ENTRY mainCS)
reality_compile_shader(SOURCE Lighting/DeferredLighting.hlsl PROFILE vs_6_6 ENTRY mainVS)
reality_compile_shader(SOURCE Lighting/DeferredLighting.hlsl PROFILE ps_6_6 ENTRY mainPS)
reality_compile_shader(SOURCE Tonemap/Tonemap.hlsl PROFILE vs_6_6 ENTRY mainVS)
reality_compile_shader(SOURCE Tonemap/Tonemap.hlsl PROFILE ps_6_6 ENTRY mainPS)

reality_finish_shaders()
