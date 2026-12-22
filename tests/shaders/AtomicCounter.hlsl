#include <lutra-gfx/Bindless.hlsli>

struct Constants
{
    uint counters;
};

[[vk::push_constant]]
Constants constants;

LGX_STORAGE_BUFFERS RWStructuredBuffer<int> counter_buffers[];

[numthreads(64, 1, 1)]
void CS(uint3 id : SV_DispatchThreadID)
{
    InterlockedAdd(counter_buffers[constants.counters][0], 1);
    InterlockedAdd(counter_buffers[constants.counters][1], int(id.x) + 1);
}
