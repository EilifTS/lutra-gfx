#include <lutra-gfx/FrameManager.h>

#include "internal/FrameManagerInternal.h"
#include "internal/MakeInternal.h"

namespace lgx
{
	template struct InternalDeleter<FrameManagerInternal>;

	FrameManager::FrameManager(GraphicsContext& ctx, u32 window_width, u32 window_height)
	{
		internal = MakeInternal<FrameManagerInternal>(*ctx.internal, window_width, window_height);
	}

	bool FrameManager::StartFrame(GraphicsContext& ctx)
	{
		return internal->StartFrame(*ctx.internal);
	}

	void FrameManager::EndFrame(GraphicsContext& ctx)
	{
		internal->EndFrame(*ctx.internal);
	}

	u32 FrameManager::FrameWidth() const { return internal->window_width; };
	u32 FrameManager::FrameHeight() const { return internal->window_height; };

	CommandBuffer& FrameManager::GetCurrentCommandBuffer()
	{
		return internal->GetCurrentCommandBuffer();
	}

	TextureView FrameManager::GetCurrentTetureView()
	{
		return internal->GetCurrentImageView();
	}
}