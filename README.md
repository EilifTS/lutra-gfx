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
