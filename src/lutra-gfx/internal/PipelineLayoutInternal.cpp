#include "PipelineLayoutInternal.h"
#include "ReadFile.h"
#include <cstring>
#include <string>
#include <vector>

namespace lgx
{
	static std::vector<uint32_t> load_spirv_data(const char* path)
	{
		const std::optional<std::vector<char>> file_data = ReadFile(path);
		if (!file_data)
		{
			FatalError(std::string("Could not read the shader ") + path);
		}

		std::vector<uint32_t> data(file_data->size() / sizeof(uint32_t));
		std::memcpy(data.data(), file_data->data(), data.size() * sizeof(uint32_t));

		constexpr uint32_t spirv_magic_number = 0x07230203;
		const bool is_whole_words = file_data->size() % sizeof(uint32_t) == 0;
		if (!is_whole_words || data.empty() || data[0] != spirv_magic_number)
		{
			FatalError(std::string("The shader is not valid SPIR-V: ") + path);
		}

		return data;
	}

	vk::UniqueShaderModule CreateShaderModule(vk::Device dev, const char* path)
	{
		const std::vector<uint32_t> data = load_spirv_data(path);
		const vk::ShaderModuleCreateInfo module_info{
			.codeSize = data.size() * 4,
			.pCode = data.data(),
		};
		return VkCheck(dev.createShaderModuleUnique(module_info));
	}

	vk::UniquePipelineLayout CreatePipelineLayout(vk::Device dev, vk::DescriptorSetLayout set_layout, u32 push_constant_size, vk::ShaderStageFlags push_constant_stages)
	{
		const vk::PushConstantRange push_constant_range{
			.stageFlags = push_constant_stages,
			.offset = 0,
			.size = push_constant_size,
		};

		const vk::PipelineLayoutCreateInfo layout_info{
			.setLayoutCount = 1,
			.pSetLayouts = &set_layout,
			.pushConstantRangeCount = push_constant_size > 0 ? 1u : 0u,
			.pPushConstantRanges = &push_constant_range,
		};
		return VkCheck(dev.createPipelineLayoutUnique(layout_info));
	}
}
