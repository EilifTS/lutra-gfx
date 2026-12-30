#include <lutra-gfx/Bindless.hlsli>

struct Constants
{
    uint texture_index;
    uint sampler_index;
};

[[vk::push_constant]]
Constants constants;

float4 VS(uint vertex_id : SV_VertexID) : SV_Position
{
    // One triangle that covers the screen
    return float4(vertex_id == 1 ? 3.0 : -1.0, vertex_id == 2 ? 3.0 : -1.0, 0.5, 1.0);
}

float4 PS(float4 position : SV_Position) : SV_Target0
{
    // As on a surface that is so tilted that a pixel covers one texel in one direction and eight in the other
    const float2 texels_per_pixel = float2(1.0, 8.0);

    uint width;
    uint height;
    lgx::textures_2d[constants.texture_index].GetDimensions(width, height);
    const float2 uv = position.xy * texels_per_pixel / float2(width, height);
    return lgx::textures_2d[constants.texture_index].Sample(lgx::samplers[constants.sampler_index], uv);
}
