# LutraGFX

## Purpose
LutraGFX is a thin layer around Vulkan and GLFW with the goal of being easy to use.

## CMake support
LutraGFX can easily be integrated as a static library using cmake.

```cmake

include(FetchContent)
FetchContent_Declare(lutra-gfx
    GIT_REPOSITORY https://github.com/EilifTS/lutra-gfx.git
    GIT_TAG <Some tag>
    GIT_SHALLOW ON
    EXCLUDE_FROM_ALL
    SYSTEM)
set(LUTRA_GFX_ENABLE_IMGUI ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(lutra-gfx)

```

The tests and samples are only built by default when LutraGFX is the main project.

## Using resources in shaders
Every storage buffer, texture and render target has an index, which shaders use to pick it. There is nothing to bind,
just give the indices to the shaders, for example with push constants:

```cpp
const u32 indices[] = { sprite_buffer.Index(), texture.Index() };
cmd_buf.BindPipeline(pipeline);
cmd_buf.PushConstants(indices, sizeof(indices));
cmd_buf.Draw(6, sprite_count);
```

```hlsl
#include <lutra-gfx/Bindless.hlsli>

LGX_STORAGE_BUFFERS StructuredBuffer<Sprite> sprite_buffers[];

const Sprite sprite = sprite_buffers[constants.sprite_buffer][instance_id];
const float4 color = lgx::textures_2d[constants.texture].Sample(lgx::samplers[lgx::linear_clamp], uv);
```

Compile the shaders with the `include` folder of the library as an include path. An index that varies within a draw or
dispatch has to be wrapped in `NonUniformResourceIndex`.

Vertices come from storage buffers too, so a pipeline has no vertex layout. The vertex shader picks its vertex with
`SV_VertexID`, which is the value from the index buffer when you draw with one:

```cpp
cmd_buf.BindIndexBuffer(index_buffer, IndexFormat::U32);
cmd_buf.DrawIndexed(index_count, instance_count);
```

```hlsl
const Vertex vertex = vertex_buffers[constants.vertex_buffer][vertex_id];
```

`DrawIndexedIndirect` does many draws in one call, with a `DrawIndexedArguments` for each in a storage buffer. A compute
shader can write them, to leave out what is not visible for example:

```cpp
cmd_buf.Dispatch(group_count, 1, 1);
cmd_buf.Barrier(arguments, ResourceUsage::ComputeReadWrite, ResourceUsage::IndirectRead);
...
cmd_buf.DrawIndexedIndirect(arguments, draw_count);
```

A `Texture` can also be made without an image, with the format and mips you need. This one gets its mips from the GPU:

```cpp
Texture texture(ctx, {
    .width = image.Width(),
    .height = image.Height(),
    .format = TextureFormat::RGBA8Srgb,
    .mip_count = CalculateMipCount(image.Width(), image.Height()),
});
cmd_buf.ScheduleUpload(image.GetDataPtr(), texture);
cmd_buf.GenerateMips(texture);
cmd_buf.Barrier(texture, ResourceUsage::TransferDst, ResourceUsage::ShaderRead);
```

`HdrImage` loads `.hdr` files, for light that is much brighter than white. It has floats, which fit
`TextureFormat::RGBA32Float`.

With `.storage = true` compute shaders can write to it, through `StorageIndex(mip)`.

A wrong index can crash the GPU without any message. To find it, run a debug build with the environment variable
`VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_GPU_ASSISTED_EXT`, which makes the Vulkan validation layer check indices.

## Measuring GPU time
A `GpuTimer` measures how long the GPU takes for what is recorded while it exists:

```cpp
{
    const GpuTimer timer(cmd_buf, "Particles");
    cmd_buf.Dispatch(group_count, 1, 1);
}
SubmitAndWait(ctx, cmd_buf);

for (const GpuTime& time : cmd_buf.GpuTimes())
{
    std::cout << time.name << ": " << time.milliseconds << " ms" << std::endl;
}
```

In a frame of a `FrameManager`, `GetCurrentCommandBuffer().GpuTimes()` has the times of some frames ago, since the GPU has
not drawn this one yet.

## Compiling your own shaders
When DXC is installed, projects that use LutraGFX can compile their shaders with its CMake function:

```cmake
lutra_gfx_compile_shader(shaders/Blur.hlsl cs shaders/Blur.cs.spv)
lutra_gfx_compile_shader(shaders/Blur.hlsl cs shaders/Blur.cs.h)
```

Both run when you build the target `compile-shaders`, and compile the function `CS` of the file. The first makes a file
that the program loads, so it has to be next to the program when it runs. The second makes a header that builds the shader
into the program, which suits a library:

```cpp
#include "shaders/Blur.cs.h"

pipeline_info.cs_code = Blur_cs;
```

Extra arguments are passed on to DXC, such as `-fvk-invert-y` for vertex shaders that were written for Direct3D.

## Compiling the shaders of LutraGFX
The compiled shaders of the samples and tests are committed, so you only need DXC to change them. If it is not in the
path or the Vulkan SDK, configure with `-DLUTRA_GFX_DXC=<path to dxc>`. Then compile all of them with:

```
cmake --build build --target compile-shaders
```
