#pragma once

#include "CommonStructs.h"
#include "GraphicsContext.h"
#include "CommandBuffer.h"
#include "Texture.h"
#include "InternalPtr.h"

namespace lgx
{
	class FrameManagerInternal;

	class FrameManager
	{
	public:
		FrameManager(GraphicsContext& ctx, u32 window_width, u32 window_height);

		/* Returns false if no frame was started (swapchain needed recreating, e.g. after a
		   resize, or the window is currently minimized) - skip rendering and EndFrame this
		   iteration and just call StartFrame again next frame. */
		bool StartFrame(GraphicsContext& ctx);
		void EndFrame(GraphicsContext& ctx);

		u32 FrameWidth() const;
		u32 FrameHeight() const;

		CommandBuffer& GetCurrentCommandBuffer();
		TextureView GetCurrentTetureView();

		InternalPtr<FrameManagerInternal> internal{};
	};
}