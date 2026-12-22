#include <lutra-gfx/Bindless.hlsli>

struct Constants
{
    uint texture_index;
    uint queries;
    uint results;
};

[[vk::push_constant]]
Constants constants;

LGX_STORAGE_BUFFERS StructuredBuffer<float4> query_buffers[];
LGX_STORAGE_BUFFERS RWStructuredBuffer<float> result_buffers[];

[numthreads(1, 1, 1)]
void CS(uint3 id : SV_DispatchThreadID)
{
    const float4 query = query_buffers[constants.queries][id.x];
    result_buffers[constants.results][id.x] = lgx::textures_3d[constants.texture_index].SampleLevel(lgx::samplers[lgx::linear_clamp], query.xyz, query.w).r;
}
