#pragma once
#include <lutra-gfx/CommonStructs.h>
#include "VulkanHPP.h"
#include <array>
#include <mutex>
#include <vector>

namespace lgx
{
	class ResourceTable;

	/* The place of a resource in one of the arrays of a ResourceTable, which is given back when this is destroyed */
	class ResourceSlot
	{
	public:
		ResourceSlot() = default;
		ResourceSlot(ResourceTable& table, u32 binding, u32 index) : table(&table), binding(binding), index(index) {}
		~ResourceSlot();

		ResourceSlot(const ResourceSlot&) = delete;
		ResourceSlot(ResourceSlot&& rhs) noexcept;
		ResourceSlot& operator=(const ResourceSlot&) = delete;
		ResourceSlot& operator=(ResourceSlot&& rhs) noexcept;

		u32 Index() const
		{
			assert(table != nullptr);
			return index;
		}

	private:
		ResourceTable* table{};
		u32 binding{};
		u32 index{};
	};

	/* The descriptor set with every resource, that shaders pick from by index. The bindings are those in
	   lutra-gfx/Bindless.hlsli.

	   A slot can be reused as soon as its resource is destroyed, since the GPU has to be done with a resource before
	   that. Resources can be created on several threads, so the slots are guarded by a mutex. */
	class ResourceTable
	{
	public:
		/* A max_anisotropy of 1 turns off anisotropic filtering, for devices that do not have it */
		ResourceTable(vk::Device dev, u64 max_storage_buffer_range, float max_anisotropy);

		ResourceTable(const ResourceTable&) = delete;
		ResourceTable& operator=(const ResourceTable&) = delete;

		ResourceSlot AddSampledImage(vk::ImageView view);
		ResourceSlot AddStorageImage(vk::ImageView view);

		/* Shaders only see the start of a buffer that is larger than what the GPU supports for a storage buffer */
		ResourceSlot AddStorageBuffer(vk::Buffer buffer, u64 size);

		vk::DescriptorSetLayout GetLayout() const { return *layout; }
		vk::DescriptorSet GetSet() const { return set; }

	private:
		friend class ResourceSlot;

		struct ArraySlots
		{
			u32 used_count{};
			std::vector<u32> freed_indices{};
		};

		ResourceSlot add_image(u32 binding, vk::DescriptorType type, vk::ImageView view);
		u32 take_index(u32 binding);
		void free_index(u32 binding, u32 index);

		vk::Device dev{};
		u64 max_storage_buffer_range{};
		std::vector<vk::UniqueSampler> samplers{};
		vk::UniqueDescriptorSetLayout layout{};
		vk::UniqueDescriptorPool pool{};
		vk::DescriptorSet set{};

		std::mutex mutex{};
		std::array<ArraySlots, 3> arrays{};
	};

	/* The name of a feature or limit that a ResourceTable needs and the device does not have, null if it has everything */
	const char* FindMissingResourceTableSupport(vk::PhysicalDevice physical_device);

	void EnableResourceTableFeatures(vk::PhysicalDeviceFeatures& features, vk::PhysicalDeviceVulkan12Features& features12);
}
