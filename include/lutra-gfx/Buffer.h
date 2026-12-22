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
		StorageBuffer,
		UniformBuffer,
	};

	class Buffer
	{
	public:
		Buffer() = default;
		Buffer(GraphicsContext& ctx, u64 size, BufferType type);

		InternalPtr<BufferInternal> internal{};

		u64 Size() const;
		void* Map(GraphicsContext& ctx);
		void Unmap(GraphicsContext& ctx);
	};
}