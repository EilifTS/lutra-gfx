FetchContent_Declare(GTest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.16.0
    GIT_SHALLOW ON
    EXCLUDE_FROM_ALL
    SYSTEM)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(GTest)

add_executable(tests tests.cpp bindless_tests.cpp texture_tests.cpp rendering_tests.cpp vma_wrapper_tests.cpp gpu_timer_tests.cpp device_selection_tests.cpp)
target_compile_features(tests PRIVATE cxx_std_20)
target_include_directories(tests PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/src/lutra-gfx)
target_link_libraries(tests lutra-gfx Vulkan-Headers volk_headers GPUOpen::VulkanMemoryAllocator GTest::gtest)
target_compile_definitions(tests PRIVATE
    TESTS_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
    TESTS_IMAGE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/images")

include(GoogleTest)

# Only GPU-assisted validation notices a wrong index into the resource table, and only synchronization validation a
# missing barrier. They need a build with asserts and an installed validation layer to do anything.
gtest_discover_tests(tests PROPERTIES
    ENVIRONMENT VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_GPU_ASSISTED_EXT,VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT
    ENVIRONMENT_MODIFICATION VK_LAYER_USE_INSTRUMENTED_SHADER_CACHE=set:false
    FAIL_REGULAR_EXPRESSION "VL ERROR")

set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
foreach(COMPUTE_SHADER AtomicCounter BindlessCopy BindlessDownsample BindlessSample BindlessStorageImages DoubleBuffer FloatAtomicAdd PushConstants Texture3DFill Texture3DFillSnorm Texture3DSample TextureFill TextureSample)
    lutra_gfx_compile_shader(${SHADER_DIR}/${COMPUTE_SHADER}.hlsl cs ${SHADER_DIR}/${COMPUTE_SHADER}.cs.spv)
endforeach()
lutra_gfx_compile_shader(${SHADER_DIR}/PushConstants.hlsl cs ${SHADER_DIR}/PushConstants.cs.h)
foreach(GRAPHICS_SHADER BindlessDraw ColoredTriangle DepthToColor FillTargets IndexedColumns SampleAtLowAngle)
    lutra_gfx_compile_shader(${SHADER_DIR}/${GRAPHICS_SHADER}.hlsl vs ${SHADER_DIR}/${GRAPHICS_SHADER}.vs.spv)
    lutra_gfx_compile_shader(${SHADER_DIR}/${GRAPHICS_SHADER}.hlsl ps ${SHADER_DIR}/${GRAPHICS_SHADER}.ps.spv)
endforeach()
