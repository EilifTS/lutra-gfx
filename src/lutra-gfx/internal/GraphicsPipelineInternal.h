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

		/* Whether the shaders pick resources from the resource table, instead of having bindings of their own */
		bool UsesResourceTable() const { return !desc_layout; }
		vk::DescriptorSetLayout GetDescriptorSetLayout() { return *desc_layout; }
		vk::PipelineLayout GetPipelineLayout() { return *layout; }
		vk::Pipeline GetPipeline() { return *pipeline; }
		u32 GetPushConstantSize() const { return push_constant_size; }

	private:
		u32 push_constant_size{};
		vk::UniqueShaderModule vs_module{};
		vk::UniqueShaderModule ps_module{};
		vk::UniqueDescriptorSetLayout desc_layout{};
		vk::UniquePipelineLayout layout{};
		vk::UniquePipeline pipeline{};
		
		std::vector<vk::UniqueSampler> samplers{};
	};
}