// A vertex shader with inputs and two permutations, for the tests of the shader library. Not used by the
// runtime.
struct Input
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float4 color : COLOR;
};

struct Output
{
    float4 position : SV_Position;
    float4 color : COLOR;
};

Output mainVS(Input input)
{
    Output output;
    output.position = float4(input.position * SCALE, 1.0);
#if TINT
    output.color = input.color * 0.5;
#else
    output.color = input.color;
#endif
    return output;
}
