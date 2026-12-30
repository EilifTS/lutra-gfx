#pragma once
#include <vector>

#include "CommonStructs.h"
#include "GraphicsContext.h"
#include "InternalPtr.h"

namespace lgx
{
	class BufferInternal;

	enum class BufferType
	{
		/* Can also hold indices for CommandBuffer::BindIndexBuffer and draws for CommandBuffer::DrawIndexedIndirect */
		StorageBuffer,
	};

	class Buffer
	{
	public:
		Buffer() = default;
		Buffer(GraphicsContext& ctx, u64 size, BufferType type);

		InternalPtr<BufferInternal> internal{};

		u64 Size() const;

		/* The index among the storage buffers of Bindless.hlsli, which another buffer can get once this one is destroyed.
		   Shaders only see the start of a buffer that is larger than what the GPU supports for a storage buffer. */
		u32 Index() const;

		void* Map(GraphicsContext& ctx);
		void Unmap(GraphicsContext& ctx);
	};
}