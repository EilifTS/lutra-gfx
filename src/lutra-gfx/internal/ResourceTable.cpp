#include "ResourceTable.h"
#include <algorithm>
#include <string>
#include <utility>

namespace lgx
{
	static constexpr u32 sampled_image_binding = 0;
	static constexpr u32 storage_image_binding = 1;
	static constexpr u32 storage_buffer_binding = 2;
	static constexpr u32 sampler_binding = 3;

	/* Indexed by the binding */
	static constexpr std::array<u32, 3> array_sizes = { 65536, 16384, 65536 };
	static constexpr std::array<const char*, 3> array_names = { "sampled images", "storage images", "storage buffers" };

	/* In the order of the constants in Bindless.hlsli */
	static constexpr std::array<std::pair<vk::Filter, vk::SamplerAddressMode>, 4> sampler_types = { {
		{ vk::Filter::eLinear, vk::SamplerAddressMode::eClampToEdge },
		{ vk::Filter::eLinear, vk::SamplerAddressMode::eRepeat },
		{ vk::Filter::eNearest, vk::SamplerAddressMode::eClampToEdge },
		{ vk::Filter::eNearest, vk::SamplerAddressMode::eRepeat },
	} };

	template <typename Features>
	struct RequiredFeature
	{
		vk::Bool32 Features::* member;
		const char* name;
	};

	static constexpr RequiredFeature<vk::PhysicalDeviceFeatures> required_features[] = {
		{ &vk::PhysicalDeviceFeatures::shaderSampledImageArrayDynamicIndexing, "shaderSampledImageArrayDynamicIndexing" },
		{ &vk::PhysicalDeviceFeatures::shaderStorageImageArrayDynamicIndexing, "shaderStorageImageArrayDynamicIndexing" },
		{ &vk::PhysicalDeviceFeatures::shaderStorageBufferArrayDynamicIndexing, "shaderStorageBufferArrayDynamicIndexing" },
	};

	static constexpr RequiredFeature<vk::PhysicalDeviceVulkan12Features> required_features12[] = {
		{ &vk::PhysicalDeviceVulkan12Features::runtimeDescriptorArray, "runtimeDescriptorArray" },
		{ &vk::PhysicalDeviceVulkan12Features::shaderSampledImageArrayNonUniformIndexing, "shaderSampledImageArrayNonUniformIndexing" },
		{ &vk::PhysicalDeviceVulkan12Features::shaderStorageBufferArrayNonUniformIndexing, "shaderStorageBufferArrayNonUniformIndexing" },
		{ &vk::PhysicalDeviceVulkan12Features::descriptorBindingPartiallyBound, "descriptorBindingPartiallyBound" },
		{ &vk::PhysicalDeviceVulkan12Features::descriptorBindingUpdateUnusedWhilePending, "descriptorBindingUpdateUnusedWhilePending" },
		{ &vk::PhysicalDeviceVulkan12Features::descriptorBindingSampledImageUpdateAfterBind, "descriptorBindingSampledImageUpdateAfterBind" },
		{ &vk::PhysicalDeviceVulkan12Features::descriptorBindingStorageImageUpdateAfterBind, "descriptorBindingStorageImageUpdateAfterBind" },
		{ &vk::PhysicalDeviceVulkan12Features::descriptorBindingStorageBufferUpdateAfterBind, "descriptorBindingStorageBufferUpdateAfterBind" },
	};

	ResourceSlot::~ResourceSlot()
	{
		if (table != nullptr)
		{
			table->free_index(binding, index);
		}
	}

	ResourceSlot::ResourceSlot(ResourceSlot&& rhs) noexcept
		: table(std::exchange(rhs.table, nullptr)), binding(rhs.binding), index(rhs.index)
	{
	}

	ResourceSlot& ResourceSlot::operator=(ResourceSlot&& rhs) noexcept
	{
		/* rhs gives back what this held when it is destroyed */
		std::swap(table, rhs.table);
		std::swap(binding, rhs.binding);
		std::swap(index, rhs.index);
		return *this;
	}

	static vk::UniqueSampler create_sampler(vk::Device dev, vk::Filter filter, vk::SamplerAddressMode address_mode, float max_anisotropy)
	{
		const bool is_anisotropic = filter == vk::Filter::eLinear && max_anisotropy > 1.0f;
		const vk::SamplerCreateInfo info{
			.magFilter = filter,
			.minFilter = filter,
			.mipmapMode = filter == vk::Filter::eLinear ? vk::SamplerMipmapMode::eLinear : vk::SamplerMipmapMode::eNearest,
			.addressModeU = address_mode,
			.addressModeV = address_mode,
			.addressModeW = address_mode,
			.anisotropyEnable = is_anisotropic,
			.maxAnisotropy = is_anisotropic ? max_anisotropy : 1.0f,
			.maxLod = vk::LodClampNone,
		};
		return VkCheck(dev.createSamplerUnique(info));
	}

	ResourceTable::ResourceTable(vk::Device dev, u64 max_storage_buffer_range, float max_anisotropy)
		: dev(dev), max_storage_buffer_range(max_storage_buffer_range)
	{
		std::array<vk::Sampler, sampler_types.size()> immutable_samplers{};
		for (size_t i = 0; i < sampler_types.size(); i++)
		{
			const auto [filter, address_mode] = sampler_types[i];
			samplers.push_back(create_sampler(dev, filter, address_mode, max_anisotropy));
			immutable_samplers[i] = *samplers.back();
		}

		constexpr vk::ShaderStageFlags stages = vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment | vk::ShaderStageFlagBits::eCompute;
		const vk::DescriptorSetLayoutBinding bindings[] = {
			{ .binding = sampled_image_binding, .descriptorType = vk::DescriptorType::eSampledImage, .descriptorCount = array_sizes[sampled_image_binding], .stageFlags = stages },
			{ .binding = storage_image_binding, .descriptorType = vk::DescriptorType::eStorageImage, .descriptorCount = array_sizes[storage_image_binding], .stageFlags = stages },
			{ .binding = storage_buffer_binding, .descriptorType = vk::DescriptorType::eStorageBuffer, .descriptorCount = array_sizes[storage_buffer_binding], .stageFlags = stages },
			{ .binding = sampler_binding, .descriptorType = vk::DescriptorType::eSampler, .descriptorCount = static_cast<u32>(sampler_types.size()), .stageFlags = stages, .pImmutableSamplers = immutable_samplers.data() },
		};

		/* Resources are added and removed while command buffers that use the set are recorded and executed */
		constexpr vk::DescriptorBindingFlags array_flags = vk::DescriptorBindingFlagBits::ePartiallyBound
			| vk::DescriptorBindingFlagBits::eUpdateAfterBind | vk::DescriptorBindingFlagBits::eUpdateUnusedWhilePending;
		const vk::DescriptorBindingFlags binding_flags[] = { array_flags, array_flags, array_flags, {} };
		const vk::DescriptorSetLayoutBindingFlagsCreateInfo binding_flags_info{
			.bindingCount = static_cast<u32>(std::size(binding_flags)),
			.pBindingFlags = binding_flags,
		};

		const vk::DescriptorSetLayoutCreateInfo layout_info{
			.pNext = &binding_flags_info,
			.flags = vk::DescriptorSetLayoutCreateFlagBits::eUpdateAfterBindPool,
			.bindingCount = static_cast<u32>(std::size(bindings)),
			.pBindings = bindings,
		};
		layout = VkCheck(dev.createDescriptorSetLayoutUnique(layout_info));

		std::vector<vk::DescriptorPoolSize> pool_sizes{};
		for (const vk::DescriptorSetLayoutBinding& binding : bindings)
		{
			pool_sizes.push_back({ .type = binding.descriptorType, .descriptorCount = binding.descriptorCount });
		}
		const vk::DescriptorPoolCreateInfo pool_info{
			.flags = vk::DescriptorPoolCreateFlagBits::eUpdateAfterBind,
			.maxSets = 1,
			.poolSizeCount = static_cast<u32>(pool_sizes.size()),
			.pPoolSizes = pool_sizes.data(),
		};
		pool = VkCheck(dev.createDescriptorPoolUnique(pool_info));

		const vk::DescriptorSetAllocateInfo allocate_info{
			.descriptorPool = *pool,
			.descriptorSetCount = 1,
			.pSetLayouts = &layout.get(),
		};
		set = VkCheck(dev.allocateDescriptorSets(allocate_info))[0];
	}

	ResourceSlot ResourceTable::AddSampledImage(vk::ImageView view)
	{
		return add_image(sampled_image_binding, vk::DescriptorType::eSampledImage, view);
	}

	ResourceSlot ResourceTable::AddStorageImage(vk::ImageView view)
	{
		return add_image(storage_image_binding, vk::DescriptorType::eStorageImage, view);
	}

	ResourceSlot ResourceTable::AddStorageBuffer(vk::Buffer buffer, u64 size)
	{
		ResourceSlot slot(*this, storage_buffer_binding, take_index(storage_buffer_binding));
		const vk::DescriptorBufferInfo buffer_info{
			.buffer = buffer,
			.offset = 0,
			.range = std::min(size, max_storage_buffer_range),
		};
		const vk::WriteDescriptorSet write{
			.dstSet = set,
			.dstBinding = storage_buffer_binding,
			.dstArrayElement = slot.Index(),
			.descriptorCount = 1,
			.descriptorType = vk::DescriptorType::eStorageBuffer,
			.pBufferInfo = &buffer_info,
		};
		dev.updateDescriptorSets(write, {});
		return slot;
	}

	ResourceSlot ResourceTable::add_image(u32 binding, vk::DescriptorType type, vk::ImageView view)
	{
		ResourceSlot slot(*this, binding, take_index(binding));
		const vk::DescriptorImageInfo image_info{
			.imageView = view,
			.imageLayout = vk::ImageLayout::eGeneral,
		};
		const vk::WriteDescriptorSet write{
			.dstSet = set,
			.dstBinding = binding,
			.dstArrayElement = slot.Index(),
			.descriptorCount = 1,
			.descriptorType = type,
			.pImageInfo = &image_info,
		};
		dev.updateDescriptorSets(write, {});
		return slot;
	}

	u32 ResourceTable::take_index(u32 binding)
	{
		const std::lock_guard lock(mutex);
		ArraySlots& slots = arrays[binding];
		if (!slots.freed_indices.empty())
		{
			const u32 index = slots.freed_indices.back();
			slots.freed_indices.pop_back();
			return index;
		}

		if (slots.used_count == array_sizes[binding])
		{
			FatalError("There can not be more than " + std::to_string(array_sizes[binding]) + " " + array_names[binding] + " at a time");
		}
		return slots.used_count++;
	}

	void ResourceTable::free_index(u32 binding, u32 index)
	{
		const std::lock_guard lock(mutex);
		arrays[binding].freed_indices.push_back(index);
	}

	const char* FindMissingResourceTableSupport(vk::PhysicalDevice physical_device)
	{
		vk::PhysicalDeviceVulkan12Features features12{};
		vk::PhysicalDeviceFeatures2 features{
			.pNext = &features12,
		};
		physical_device.getFeatures2(&features);

		for (const auto& [member, name] : required_features)
		{
			if (!(features.features.*member))
			{
				return name;
			}
		}
		for (const auto& [member, name] : required_features12)
		{
			if (!(features12.*member))
			{
				return name;
			}
		}

		/* Vulkan guarantees far more than this for the features above, but MoltenVK does not on older Macs */
		vk::PhysicalDeviceVulkan12Properties properties12{};
		vk::PhysicalDeviceProperties2 properties{
			.pNext = &properties12,
		};
		physical_device.getProperties2(&properties);

		const bool has_room_for_arrays =
			std::min(properties12.maxPerStageDescriptorUpdateAfterBindSampledImages, properties12.maxDescriptorSetUpdateAfterBindSampledImages) >= array_sizes[sampled_image_binding]
			&& std::min(properties12.maxPerStageDescriptorUpdateAfterBindStorageImages, properties12.maxDescriptorSetUpdateAfterBindStorageImages) >= array_sizes[storage_image_binding]
			&& std::min(properties12.maxPerStageDescriptorUpdateAfterBindStorageBuffers, properties12.maxDescriptorSetUpdateAfterBindStorageBuffers) >= array_sizes[storage_buffer_binding];
		return has_room_for_arrays ? nullptr : "enough update after bind descriptors";
	}

	void EnableResourceTableFeatures(vk::PhysicalDeviceFeatures& features, vk::PhysicalDeviceVulkan12Features& features12)
	{
		for (const auto& [member, name] : required_features)
		{
			features.*member = true;
		}
		for (const auto& [member, name] : required_features12)
		{
			features12.*member = true;
		}
	}
}
