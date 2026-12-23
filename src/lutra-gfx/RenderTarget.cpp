#include <lutra-gfx/RenderTarget.h>

#include "internal/RenderTargetInternal.h"
#include "internal/CommonHelpers.h"
#include "internal/MakeInternal.h"

namespace lgx
{
	template struct InternalDeleter<RenderTargetInternal>;

	RenderTarget::RenderTarget(GraphicsContext& ctx, u32 width, u32 height, TextureFormat format)
	{
		internal = MakeInternal<RenderTargetInternal>(*ctx.internal, width, height, format);
	}

	u32 RenderTarget::Width() const { return internal->image.extent.width; }
	u32 RenderTarget::Height() const { return internal->image.extent.height; }
	TextureFormat RenderTarget::Format() const { return internal->image.format; }

	u32 RenderTarget::Index() const
	{
		return internal->image.sampled_slot.Index();
	}

	u32 RenderTarget::StorageIndex() const
	{
		if (internal->image.storage_slots.empty())
		{
			FatalError("The GPU does not support compute shaders that write to render targets with the format " + vk::to_string(convert_texture_format(Format())));
		}
		return internal->image.storage_slots[0].Index();
	}

	TextureView RenderTarget::DefaultView() const
	{
		return *internal->image.view;
	}

#ifdef USE_IMGUI
	void* RenderTarget::GetImGuiID() const {
		return static_cast<void*>(internal->imgui_set);
	}
#endif
}
