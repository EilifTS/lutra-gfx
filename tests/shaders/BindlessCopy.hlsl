#include <lutra-gfx/Bindless.hlsli>

struct Constants
{
    uint source;
    uint destination;
};

[[vk::push_constant]]
Constants constants;

LGX_STORAGE_BUFFERS StructuredBuffer<uint> sources[];
LGX_STORAGE_BUFFERS RWStructuredBuffer<uint> destinations[];

[numthreads(1, 1, 1)]
void CS(uint3 id : SV_DispatchThreadID)
{
    destinations[constants.destination][id.x] = sources[constants.source][id.x];
}
