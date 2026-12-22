#pragma once
#include "GraphicsContext.h"
#include "CommonStructs.h"
#include "InternalPtr.h"

namespace lgx
{
	class RenderTargetInternal;

	class RenderTarget
	{
	public:
		RenderTarget() = default;
		RenderTarget(GraphicsContext& ctx, u32 width, u32 height);

		u32 Width() const;
		u32 Height() const;

		TextureView DefaultView() const;

#ifdef USE_IMGUI
		void* GetImGuiID() const;
#endif

		InternalPtr<RenderTargetInternal> internal{};
	};
}
