#pragma once
#include <lutra-gfx/CommonStructs.h>
#include "VulkanHPP.h"

namespace lgx
{
	/* Used by both GraphicsPipelineInternal and ComputePipelineInternal, only the creation of the pipeline itself differs */

	vk::UniqueShaderModule CreateShaderModule(vk::Device dev, const char* path, ShaderCode code);

	vk::UniquePipelineLayout CreatePipelineLayout(vk::Device dev, vk::DescriptorSetLayout set_layout, u32 push_constant_size, vk::ShaderStageFlags push_constant_stages);
}
