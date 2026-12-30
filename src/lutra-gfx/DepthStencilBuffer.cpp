#include <lutra-gfx/DepthStencilBuffer.h>

#include "internal/DepthStencilBufferInternal.h"
#include "internal/CommonHelpers.h"
#include "internal/MakeInternal.h"

namespace lgx
{
	template struct InternalDeleter<DepthStencilBufferInternal>;

	DepthStencilBuffer::DepthStencilBuffer(GraphicsContext& ctx, u32 width, u32 height, DepthStencilFormat format)
	{
		internal = MakeInternal<DepthStencilBufferInternal>(*ctx.internal, width, height, convert_ds_format(format));
	}

	u32 DepthStencilBuffer::Width() const {
		return internal->width;
	}

	u32 DepthStencilBuffer::Height() const {
		return internal->height;
	}

	TextureView DepthStencilBuffer::DefaultView() const {
		return *internal->view;
	}

	u32 DepthStencilBuffer::Index() const {
		return internal->sampled_slot.Index();
	}
}