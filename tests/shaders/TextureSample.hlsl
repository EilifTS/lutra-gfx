#include <lutra-gfx/Bindless.hlsli>

[[vk::push_constant]]
struct
{
    uint texture_index;
    uint sampler_index;
    uint results;
    float u;
    float v;
    float mip;
} constants;

LGX_STORAGE_BUFFERS RWStructuredBuffer<float4> result_buffers[];

[numthreads(1, 1, 1)]
void CS()
{
    const float2 uv = float2(constants.u, constants.v);
    result_buffers[constants.results][0] = lgx::textures_2d[constants.texture_index].SampleLevel(lgx::samplers[constants.sampler_index], uv, constants.mip);
}
