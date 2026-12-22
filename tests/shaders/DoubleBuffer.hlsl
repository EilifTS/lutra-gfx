#include <lutra-gfx/Bindless.hlsli>

struct Constants
{
    uint buffer_index;
};

[[vk::push_constant]]
Constants constants;

LGX_STORAGE_BUFFERS RWStructuredBuffer<uint> buffers[];

[numthreads(1, 1, 1)]
void CS(uint3 id : SV_DispatchThreadID)
{
    buffers[constants.buffer_index][id.x] = buffers[constants.buffer_index][id.x] * 2;
}
