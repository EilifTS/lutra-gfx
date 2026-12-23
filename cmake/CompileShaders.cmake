# The compiled shaders are committed, so that DXC is only needed to change them. Build the target compile-shaders to update them.
find_program(LUTRA_GFX_DXC dxc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin" DOC "The DirectX shader compiler, with SPIR-V support")

if (NOT LUTRA_GFX_DXC)
    message(STATUS "DXC was not found, set LUTRA_GFX_DXC to be able to build compile-shaders")
endif()

# Compiles one stage (vs, ps or cs) of an HLSL file, whose entry point is the stage in upper case. Projects that use
# lutra-gfx can call it too.
#
# If the output path ends with .h it becomes a header, with the shader in an array for vs_code, ps_code or cs_code. The
# array is named after the file, so Blur.cs.h has Blur_cs in it. Otherwise it becomes a SPIR-V file.
#
# Arguments after the output path are passed on to DXC.
function(lutra_gfx_compile_shader hlsl_path stage output_path)
    if (NOT LUTRA_GFX_DXC)
        return()
    endif()

    cmake_path(ABSOLUTE_PATH hlsl_path)
    cmake_path(ABSOLUTE_PATH output_path)
    cmake_path(GET output_path FILENAME output_name)
    cmake_path(GET output_path EXTENSION LAST_ONLY output_extension)

    if (output_extension STREQUAL ".h")
        cmake_path(GET output_path STEM LAST_ONLY shader_name)
        string(MAKE_C_IDENTIFIER ${shader_name} array_name)
        set(output_arguments -Fh ${output_path} -Vn ${array_name})
    else()
        set(output_arguments -Fo ${output_path})
    endif()

    if (NOT TARGET compile-shaders)
        add_custom_target(compile-shaders)
    endif()

    string(TOUPPER ${stage} entry_point)
    set(target_name compile-${PROJECT_NAME}-${output_name})
    add_custom_target(${target_name}
        COMMAND ${LUTRA_GFX_DXC} -spirv -T ${stage}_6_0 -E ${entry_point} -I ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../include ${ARGN} ${hlsl_path} ${output_arguments}
        VERBATIM)
    add_dependencies(compile-shaders ${target_name})
endfunction()
