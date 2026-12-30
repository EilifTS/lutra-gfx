#include <lutra-gfx/Bindless.hlsli>

struct Constants
{
    uint texture_indices;
};

[[vk::push_constant]]
Constants constants;

LGX_STORAGE_BUFFERS StructuredBuffer<uint> index_buffers[];

float4 VS(uint vertex_id : SV_VertexID) : SV_Position
{
    // One triangle that covers the screen
    return float4(vertex_id == 1 ? 3.0 : -1.0, vertex_id == 2 ? 3.0 : -1.0, 0.5, 1.0);
}

float4 PS(float4 position : SV_Position) : SV_Target0
{
    const uint texture_index = index_buffers[constants.texture_indices][uint(position.x)];
    return lgx::textures_2d[NonUniformResourceIndex(texture_index)].Sample(lgx::samplers[lgx::point_clamp], float2(0.5, 0.5));
}
