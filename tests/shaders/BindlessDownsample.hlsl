#include <lutra-gfx/Bindless.hlsli>

struct Constants
{
    uint texture_index;
    uint source_mip;
    uint destination;
};

[[vk::push_constant]]
Constants constants;

LGX_STORAGE_IMAGES [[vk::image_format("r32f")]] RWTexture3D<float> images[];

[numthreads(1, 1, 1)]
void CS(uint3 id : SV_DispatchThreadID)
{
    uint3 size;
    images[constants.destination].GetDimensions(size.x, size.y, size.z);

    // The middle of a texel is the corner between eight texels of the mip before, so this is their average
    const float3 uvw = (float3(id) + 0.5) / float3(size);
    images[constants.destination][id] = lgx::textures_3d[constants.texture_index].SampleLevel(lgx::samplers[lgx::linear_clamp], uvw, constants.source_mip).r;
}
