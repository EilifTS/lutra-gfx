// The resources that shaders pick by the index that lutra-gfx gives them.
//
// The index has to be wrapped in NonUniformResourceIndex if it can differ between the threads of a dispatch or the
// vertices and pixels of a draw. Storage images do not support that, their index always has to be the same.
#ifndef LUTRA_GFX_BINDLESS_HLSLI
#define LUTRA_GFX_BINDLESS_HLSLI

// Goes in front of an array of your own type, since HLSL can not declare one for every type:
//     LGX_STORAGE_BUFFERS StructuredBuffer<Sprite> sprite_buffers[];
//     LGX_STORAGE_IMAGES [[vk::image_format("rgba8")]] RWTexture2D<float4> images[];
// The image format is that of the texture: r8, r8snorm, r16f, r32f, rg16f, rgba8, rgba8snorm, rgba16f or rgba32f.
// There can be several arrays, with different types. Each has every resource in it, so the type has to fit the index.
#define LGX_STORAGE_IMAGES [[vk::binding(1, 0)]]
#define LGX_STORAGE_BUFFERS [[vk::binding(2, 0)]]

namespace lgx
{
    // Texture::Index() and RenderTarget::Index()
    [[vk::binding(0, 0)]]
    Texture2D textures_2d[];

    // Texture3D::Index()
    [[vk::binding(0, 0)]]
    Texture3D textures_3d[];

    [[vk::binding(3, 0)]]
    SamplerState samplers[4];

    // The linear ones also blend between mips, and keep surfaces sharp that are seen at a low angle
    static const uint linear_clamp = 0;
    static const uint linear_wrap = 1;
    static const uint point_clamp = 2;
    static const uint point_wrap = 3;
}

#endif
