#include <lutra-gfx/RenderTarget.h>

#include "internal/RenderTargetInternal.h"
#include "internal/MakeInternal.h"

namespace lgx
{
	template struct InternalDeleter<RenderTargetInternal>;

	RenderTarget::RenderTarget(GraphicsContext& ctx, u32 width, u32 height)
	{
		internal = MakeInternal<RenderTargetInternal>(*ctx.internal, width, height);
	}

	u32 RenderTarget::Width() const {
		return internal->width;
	}

	u32 RenderTarget::Height() const {
		return internal->height;
	}

	u32 RenderTarget::Index() const {
		return internal->sampled_slot.Index();
	}

	u32 RenderTarget::StorageIndex() const {
		return internal->storage_slot.Index();
	}

	TextureView RenderTarget::DefaultView() const {
		return *internal->view;
	}

#ifdef USE_IMGUI
	void* RenderTarget::GetImGuiID() const {
		return static_cast<void*>(internal->imgui_set);
	}
#endif
}
