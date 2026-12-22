#pragma once
#include "GraphicsContext.h"
#include "CommonStructs.h"
#include "InternalPtr.h"

namespace lgx
{
	class DepthStencilBufferInternal;

	class DepthStencilBuffer
	{
	public:
		DepthStencilBuffer() = default;
		DepthStencilBuffer(GraphicsContext& ctx, u32 width, u32 height, DepthStencilFormat format);

		InternalPtr<DepthStencilBufferInternal> internal{};

		u32 Width() const;
		u32 Height() const;

		TextureView DefaultView() const;
	};
}