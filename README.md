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
set(LUTRA_GFX_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LUTRA_GFX_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(lutra-gfx)

```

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

A wrong index can crash the GPU without any message. To find it, run a debug build with the environment variable
`VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_GPU_ASSISTED_EXT`, which makes the Vulkan validation layer check indices.

Pipelines can also have bindings of their own, that are added to the pipeline info and set with the Bind functions of
`CommandBuffer`. Uniform buffers can only be used that way.

## Using Vulkan directly
The library hides Vulkan, but `lutra-gfx/Native.h` gives access to the handles behind its objects. Link to
`lutra-gfx-native` instead of `lutra-gfx` to use it. The Vulkan functions come from volk, so do not link to the
Vulkan loader yourself.

```cpp
#include <lutra-gfx/Native.h>

vkCmdFillBuffer(lgx::GetVkCommandBuffer(cmd_buf), lgx::GetVkBuffer(buffer), 0, VK_WHOLE_SIZE, 0);
```

## Compiling the shaders
The compiled shaders of the samples and tests are committed, so you only need DXC to change them. If it is not in the
path or the Vulkan SDK, configure with `-DLUTRA_GFX_DXC=<path to dxc>`. Then compile all of them with:

```
cmake --build build --target compile-shaders
```
