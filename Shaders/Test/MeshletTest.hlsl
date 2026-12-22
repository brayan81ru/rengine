// A triangle that covers the target, from a mesh shader, with a color read from a buffer: by the mesh shader
// itself, or by the amplification shader that launches it.

StructuredBuffer<float4> g_Colors : register(t0);
RWStructuredBuffer<float4> g_Output : register(u1);

struct Payload
{
    float4 color;
};

struct Vertex
{
    float4 position : SV_Position;
    float4 color : COLOR0;
};

groupshared Payload g_Payload;

[numthreads(1, 1, 1)]
void mainAS()
{
    g_Payload.color = g_Colors[0];
    DispatchMesh(1, 1, 1, g_Payload);
}

Vertex Corner(uint index, float4 color)
{
    Vertex output;
    output.position = float4(float2((index << 1) & 2, index & 2) * 2.0 - 1.0, 0.5, 1.0);
    output.color = color;
    return output;
}

[outputtopology("triangle")]
[numthreads(1, 1, 1)]
void mainMS(out vertices Vertex corners[3], out indices uint3 triangles[1])
{
    SetMeshOutputCounts(3, 1);
    for (uint i = 0; i < 3; ++i)
    {
        corners[i] = Corner(i, g_Colors[0]);
    }
    triangles[0] = uint3(0, 1, 2);
}

[outputtopology("triangle")]
[numthreads(1, 1, 1)]
void PayloadMS(in payload Payload input, out vertices Vertex corners[3], out indices uint3 triangles[1])
{
    SetMeshOutputCounts(3, 1);
    for (uint i = 0; i < 3; ++i)
    {
        corners[i] = Corner(i, input.color);
    }
    triangles[0] = uint3(0, 1, 2);
}

float4 mainPS(Vertex input) : SV_Target0
{
    return input.color;
}

// Green, written on the GPU for the mesh shader to read.
[numthreads(1, 1, 1)]
void FillCS()
{
    g_Output[0] = float4(0.0, 1.0, 0.0, 1.0);
}
