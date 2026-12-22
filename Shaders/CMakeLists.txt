reality_compile_shader(SOURCE Test/BuildTest.hlsl PROFILE cs_6_6 ENTRY main)
reality_compile_shader(SOURCE Test/BindlessTest.hlsl PROFILE cs_6_6 ENTRY main)
reality_compile_shader(SOURCE Sandbox/Quad.hlsl PROFILE vs_6_6 ENTRY mainVS)
reality_compile_shader(SOURCE Sandbox/Quad.hlsl PROFILE ps_6_6 ENTRY mainPS)

get_property(shader_outputs GLOBAL PROPERTY REALITY_SHADER_OUTPUTS)
add_custom_target(RealityShaders ALL DEPENDS ${shader_outputs})
