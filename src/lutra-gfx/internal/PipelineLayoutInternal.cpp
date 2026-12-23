#include "PipelineLayoutInternal.h"
#include "ReadFile.h"
#include <cstring>
#include <string>
#include <vector>

namespace lgx
{
	/* Vulkan takes words, which bytes from a file or an array are not always aligned to */
	static std::vector<uint32_t> convert_to_spirv_words(const void* bytes, size_t size, const char* shader_name)
	{
		std::vector<uint32_t> words(size / sizeof(uint32_t));
		std::memcpy(words.data(), bytes, words.size() * sizeof(uint32_t));

		constexpr uint32_t spirv_magic_number = 0x07230203;
		const bool is_whole_words = size % sizeof(uint32_t) == 0;
		if (!is_whole_words || words.empty() || words[0] != spirv_magic_number)
		{
			FatalError(std::string("The shader is not valid SPIR-V: ") + shader_name);
		}

		return words;
	}

	static std::vector<uint32_t> load_spirv_words(const char* path, ShaderCode code)
	{
		if (!code.empty())
		{
			return convert_to_spirv_words(code.data(), code.size(), "the code in memory");
		}

		if (path == nullptr)
		{
			FatalError("A pipeline has a shader with neither a path nor code");
		}

		const std::optional<std::vector<char>> file_bytes = ReadFile(path);
		if (!file_bytes)
		{
			FatalError(std::string("Could not read the shader ") + path);
		}
		return convert_to_spirv_words(file_bytes->data(), file_bytes->size(), path);
	}

	vk::UniqueShaderModule CreateShaderModule(vk::Device dev, const char* path, ShaderCode code)
	{
		const std::vector<uint32_t> words = load_spirv_words(path, code);
		const vk::ShaderModuleCreateInfo module_info{
			.codeSize = words.size() * sizeof(uint32_t),
			.pCode = words.data(),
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
