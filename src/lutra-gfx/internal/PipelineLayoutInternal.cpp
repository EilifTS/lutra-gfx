#include "PipelineLayoutInternal.h"
#include "ReadFile.h"
#include <cstring>
#include <string>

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

	static vk::DescriptorType convertDescriptorType(PipelineBinding::Type type)
	{
		switch (type)
		{
		case PipelineBinding::Type::Sampler: return vk::DescriptorType::eSampler;
		case PipelineBinding::Type::SampledImage: return vk::DescriptorType::eSampledImage;
		case PipelineBinding::Type::StorageImage: return vk::DescriptorType::eStorageImage;
		case PipelineBinding::Type::UniformBuffer: return vk::DescriptorType::eUniformBuffer;
		case PipelineBinding::Type::StorageBuffer: return vk::DescriptorType::eStorageBuffer;
		}
		assert(0);
		return vk::DescriptorType::eSampler;
	}

	static vk::ShaderStageFlagBits convertDescriptorStage(PipelineBinding::Stage stage)
	{
		switch (stage)
		{
		case PipelineBinding::Stage::Vertex: return vk::ShaderStageFlagBits::eVertex;
		case PipelineBinding::Stage::Fragment: return vk::ShaderStageFlagBits::eFragment;
		case PipelineBinding::Stage::Compute: return vk::ShaderStageFlagBits::eCompute;
		}
		assert(0);
		return vk::ShaderStageFlagBits::eVertex;
	}

	static vk::Filter getFilter(SamplerType type)
	{
		switch (type)
		{
		case SamplerType::LinearClamp:
		case SamplerType::LinearWrap:
			return vk::Filter::eLinear;
		case SamplerType::PointClamp:
		case SamplerType::PointWrap:
			return vk::Filter::eNearest;
		default:
			assert(0);
		}
		return vk::Filter::eLinear;
	}

	static vk::SamplerAddressMode getAddressMode(SamplerType type)
	{
		switch (type)
		{
		case SamplerType::LinearClamp:
		case SamplerType::PointClamp:
			return vk::SamplerAddressMode::eClampToEdge;
		case SamplerType::LinearWrap:
		case SamplerType::PointWrap:
			return vk::SamplerAddressMode::eRepeat;
		default:
			assert(0);
		}
		return vk::SamplerAddressMode::eClampToEdge;
	}

	vk::UniqueSampler CreateSampler(vk::Device dev, SamplerType type)
	{
		const vk::Filter filter = getFilter(type);
		const vk::SamplerAddressMode address_mode = getAddressMode(type);

		const vk::SamplerCreateInfo info{
			.magFilter = filter,
			.minFilter = filter,
			.addressModeU = address_mode,
			.addressModeV = address_mode,
			.addressModeW = address_mode,
			.maxLod = vk::LodClampNone,
		};

		return VkCheck(dev.createSamplerUnique(info));
	}

	static void create_descriptor_set_layout(vk::Device dev, const std::vector<PipelineBinding>& bindings, PipelineLayoutResult& result)
	{
		std::vector<vk::DescriptorSetLayoutBinding> desc_layout_bindings{};

		/* Reserve up front: bindings below take the address of a `samplers` element, which would
		   dangle if a later push_back reallocated the vector. */
		result.samplers.reserve(bindings.size());

		for (u32 i = 0; i < static_cast<u32>(bindings.size()); i++)
		{
			const PipelineBinding& b = bindings[i];
			if (b.type == PipelineBinding::Type::Sampler)
			{
				result.samplers.push_back(CreateSampler(dev, b.sampler_type));

				desc_layout_bindings.push_back({
					.binding = b.binding_index,
					.descriptorType = convertDescriptorType(b.type),
					.descriptorCount = b.count,
					.stageFlags = convertDescriptorStage(b.stage),
					.pImmutableSamplers = &result.samplers.back().get()
				});
			}
			else
			{
				desc_layout_bindings.push_back({
					.binding = b.binding_index,
					.descriptorType = convertDescriptorType(b.type),
					.descriptorCount = b.count,
					.stageFlags = convertDescriptorStage(b.stage),
				});
			}
		}

		const vk::DescriptorSetLayoutCreateInfo desc_layout_info{
			.bindingCount = static_cast<u32>(desc_layout_bindings.size()),
			.pBindings = desc_layout_bindings.data(),
		};
		result.desc_layout = VkCheck(dev.createDescriptorSetLayoutUnique(desc_layout_info));
	}

	PipelineLayoutResult CreatePipelineLayout(vk::Device dev, vk::DescriptorSetLayout resource_table_layout, const std::vector<PipelineBinding>& bindings, u32 push_constant_size, vk::ShaderStageFlags push_constant_stages)
	{
		PipelineLayoutResult result{};
		vk::DescriptorSetLayout set_layout = resource_table_layout;
		if (!bindings.empty())
		{
			create_descriptor_set_layout(dev, bindings, result);
			set_layout = *result.desc_layout;
		}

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
		result.layout = VkCheck(dev.createPipelineLayoutUnique(layout_info));

		return result;
	}
}
