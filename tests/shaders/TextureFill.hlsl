#include <lutra-gfx/Bindless.hlsli>

[[vk::push_constant]]
struct
{
    uint image;
} constants;

LGX_STORAGE_IMAGES [[vk::image_format("rgba16f")]] RWTexture2D<float4> images[];

[numthreads(4, 2, 1)]
void CS(uint3 id : SV_DispatchThreadID)
{
    images[constants.image][id.xy] = float4(id.x, id.y, 0.5, -2.0);
}
