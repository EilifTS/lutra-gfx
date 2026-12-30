#include <lutra-gfx/Bindless.hlsli>

struct Constants
{
    uint image_2d;
    uint image_3d;
};

[[vk::push_constant]]
Constants constants;

LGX_STORAGE_IMAGES [[vk::image_format("rgba8")]] RWTexture2D<float4> images_2d[];
LGX_STORAGE_IMAGES [[vk::image_format("r32f")]] RWTexture3D<float> images_3d[];

[numthreads(1, 1, 1)]
void CS()
{
    images_2d[constants.image_2d][uint2(0, 0)] = float4(1.0, 0.0, 1.0, 0.0);
    images_3d[constants.image_3d][uint3(0, 0, 0)] = 7.0;
}
