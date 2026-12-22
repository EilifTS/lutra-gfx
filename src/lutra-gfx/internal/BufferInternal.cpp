#include "BufferInternal.h"

namespace lgx
{
	BufferInternal::BufferInternal(GraphicsContextInternal& ctx, u64 size, vk::BufferUsageFlags usage, VmaAllocationCreateFlags vma_flags)
		: size(size)
	{
		const vk::BufferCreateInfo buffer_info{
			.size = size,
			.usage = usage,
		};

		is_uniform_buffer = false;
		if ((usage & vk::BufferUsageFlagBits::eUniformBuffer) == vk::BufferUsageFlagBits::eUniformBuffer)
		{
			is_uniform_buffer = true;
		}

		VmaAllocationCreateInfo vma_info{};
		vma_info.usage = VMA_MEMORY_USAGE_AUTO;
		vma_info.flags = vma_flags;

		buffer = VMACreateBuffer(ctx.vma_allocator, &buffer_info, &vma_info, nullptr);

		if (usage & vk::BufferUsageFlagBits::eStorageBuffer)
		{
			storage_slot = ctx.resource_table->AddStorageBuffer(buffer.GetBuffer(), size);
		}
	}

	void* BufferInternal::Map(vk::Device device)
	{
		void* mapped_ptr = nullptr;
		VkCheck(vmaMapMemory(buffer.GetAllocator(), buffer.GetAllocation(), &mapped_ptr));
		return mapped_ptr;
	}

	void BufferInternal::Unmap(vk::Device device)
	{
		vmaUnmapMemory(buffer.GetAllocator(), buffer.GetAllocation());
	}
}