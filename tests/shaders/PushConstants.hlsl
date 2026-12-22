#include <lutra-gfx/Bindless.hlsli>

struct Constants
{
    uint index;
    uint value;
    uint results;
};

[[vk::push_constant]]
Constants constants;

LGX_STORAGE_BUFFERS RWStructuredBuffer<uint> result_buffers[];

[numthreads(1, 1, 1)]
void CS()
{
    result_buffers[constants.results][constants.index] = constants.value * 2;
}
