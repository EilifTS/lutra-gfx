#include <lutra-gfx/Bindless.hlsli>

struct Constants
{
    uint texture_2d;
    uint texture_3d;
    uint sampler_index;
    uint results;
    float u;
};

[[vk::push_constant]]
Constants constants;

LGX_STORAGE_BUFFERS RWStructuredBuffer<float> result_buffers[];

[numthreads(1, 1, 1)]
void CS()
{
    const SamplerState texture_sampler = lgx::samplers[constants.sampler_index];
    result_buffers[constants.results][0] = lgx::textures_2d[constants.texture_2d].SampleLevel(texture_sampler, float2(constants.u, 0.5), 0).r;
    result_buffers[constants.results][1] = lgx::textures_3d[constants.texture_3d].SampleLevel(texture_sampler, float3(constants.u, 0.5, 0.5), 0).r;
}
