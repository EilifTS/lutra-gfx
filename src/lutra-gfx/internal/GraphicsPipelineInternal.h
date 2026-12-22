#pragma once
#include <lutra-gfx/CommonStructs.h>
#include <lutra-gfx/GraphicsPipeline.h>
#include "GraphicsContextInternal.h"
#include "VulkanHPP.h"

namespace lgx
{
	class GraphicsPipelineInternal
	{
	public:
		GraphicsPipelineInternal(GraphicsContextInternal& ctx, const GraphicsPipelineInfo& info);

		vk::PipelineLayout GetPipelineLayout() { return *layout; }
		vk::Pipeline GetPipeline() { return *pipeline; }
		u32 GetPushConstantSize() const { return push_constant_size; }

	private:
		u32 push_constant_size{};
		vk::UniqueShaderModule vs_module{};
		vk::UniqueShaderModule ps_module{};
		vk::UniquePipelineLayout layout{};
		vk::UniquePipeline pipeline{};
	};
}