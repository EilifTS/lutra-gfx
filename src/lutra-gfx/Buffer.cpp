#include <lutra-gfx/Buffer.h>
#include "internal/BufferInternal.h"
#include "internal/MakeInternal.h"

namespace lgx
{
	template struct InternalDeleter<BufferInternal>;

	Buffer::Buffer(GraphicsContext& ctx, u64 size, BufferType type)
	{
		vk::BufferUsageFlags usage_flags = vk::BufferUsageFlagBits::eTransferSrc | vk::BufferUsageFlagBits::eTransferDst;

		if (type == BufferType::StorageBuffer)
		{
			usage_flags |= vk::BufferUsageFlagBits::eStorageBuffer;
		}
		else if (type == BufferType::UniformBuffer)
		{
			usage_flags |= vk::BufferUsageFlagBits::eUniformBuffer;
		}

		internal = MakeInternal<BufferInternal>(*ctx.internal, size, usage_flags, VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT);
	}

	u32 Buffer::Index() const { return internal->storage_slot.Index(); }
	u64 Buffer::Size() const { return internal->Size(); }
	void* Buffer::Map(GraphicsContext& ctx) { return internal->Map(*ctx.internal->device); }
	void Buffer::Unmap(GraphicsContext& ctx) { internal->Unmap(*ctx.internal->device); }
}