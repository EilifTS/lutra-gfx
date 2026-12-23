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
		RenderTarget(GraphicsContext& ctx, u32 width, u32 height, TextureFormat format = TextureFormat::RGBA8);

		u32 Width() const;
		u32 Height() const;
		TextureFormat Format() const;

		TextureView DefaultView() const;

		/* The index in lgx::textures_2d of Bindless.hlsli, to sample it. Another texture can get the indices of a
		   render target once it is destroyed. */
		u32 Index() const;

		/* The index among the storage images of Bindless.hlsli, for compute shaders to write to it. The format has to
		   support that on the GPU, see TextureDescription::storage. */
		u32 StorageIndex() const;

#ifdef USE_IMGUI
		void* GetImGuiID() const;
#endif

		InternalPtr<RenderTargetInternal> internal{};
	};
}
