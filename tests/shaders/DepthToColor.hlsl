#include <lutra-gfx/Bindless.hlsli>

[[vk::push_constant]]
struct
{
    float depth;
    uint depth_texture;
} constants;

float4 VS(uint vertex_id : SV_VertexID) : SV_Position
{
    // One triangle that covers the screen
    return float4(vertex_id == 1 ? 3.0 : -1.0, vertex_id == 2 ? 3.0 : -1.0, constants.depth, 1.0);
}

float4 PS(float4 position : SV_Position) : SV_Target0
{
    return float4(lgx::textures_2d[constants.depth_texture].Load(int3(position.xy, 0)).r, 0.0, 0.0, 0.0);
}
