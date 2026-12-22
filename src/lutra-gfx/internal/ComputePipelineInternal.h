#pragma once
#include <lutra-gfx/CommonStructs.h>
#include "GraphicsContextInternal.h"
#include "VulkanHPP.h"

namespace lgx
{
	class ComputePipelineInternal
	{
	public:
		ComputePipelineInternal(GraphicsContextInternal& ctx, const ComputePipelineInfo& info);

		vk::PipelineLayout GetPipelineLayout() { return *layout; }
		vk::Pipeline GetPipeline() { return *pipeline; }
		u32 GetPushConstantSize() const { return push_constant_size; }

	private:
		u32 push_constant_size{};
		vk::UniqueShaderModule cs_module{};
		vk::UniquePipelineLayout layout{};
		vk::UniquePipeline pipeline{};
	};
}
