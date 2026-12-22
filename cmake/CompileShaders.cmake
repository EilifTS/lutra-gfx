# The compiled shaders are committed, so that DXC is only needed to change them. Build the target compile-shaders to update them.
find_program(LUTRA_GFX_DXC dxc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin" DOC "The DirectX shader compiler, with SPIR-V support")

if (LUTRA_GFX_DXC)
    add_custom_target(compile-shaders)
else()
    message(STATUS "DXC was not found, set LUTRA_GFX_DXC to be able to build compile-shaders")
endif()

# Compiles one stage (vs, ps or cs) of an HLSL file, whose entry point is the stage in upper case
function(lutra_gfx_compile_shader hlsl_path stage spv_path)
    if (NOT LUTRA_GFX_DXC)
        return()
    endif()

    string(TOUPPER ${stage} entry_point)
    get_filename_component(spv_name ${spv_path} NAME)
    add_custom_target(compile-${spv_name}
        COMMAND ${LUTRA_GFX_DXC} -spirv -T ${stage}_6_0 -E ${entry_point} -I ${PROJECT_SOURCE_DIR}/include ${hlsl_path} -Fo ${spv_path}
        VERBATIM)
    add_dependencies(compile-shaders compile-${spv_name})
endfunction()
