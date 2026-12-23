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

		/* The index in lgx::textures_2d of Bindless.hlsli, to read the depth from the red channel. Not every GPU can filter
		   it, so use Load or a point sampler. It can not be read while it is rendered to, so a Barrier from DepthAttachment
		   to ShaderRead is needed first. Another texture can get the index once this one is destroyed. */
		u32 Index() const;
	};
}