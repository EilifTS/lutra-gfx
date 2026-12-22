#include <lutra-gfx/Bindless.hlsli>

struct Constants
{
    uint output;
};

[[vk::push_constant]]
Constants constants;

LGX_STORAGE_IMAGES [[vk::image_format("r8snorm")]] RWTexture3D<float> images[];

[numthreads(4, 4, 4)]
void CS(uint3 id : SV_DispatchThreadID)
{
    uint3 size;
    images[constants.output].GetDimensions(size.x, size.y, size.z);
    if (all(id < size))
    {
        images[constants.output][id] = -1.0 + 2.0 * float(id.x) / float(size.x - 1);
    }
}
