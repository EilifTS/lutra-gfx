#pragma once

#include "GraphicsContext.h"
#include "Image.h"
#include "CommonStructs.h"
#include "InternalPtr.h"

namespace lgx
{
	class TextureInternal;

	class Texture
	{
	public:
		Texture() = default;
		Texture(GraphicsContext& ctx, const Image& image);

		InternalPtr<TextureInternal> internal{};

		u32 Width() const;
		u32 Height() const;

		TextureView DefaultView() const;

		/* The index in lgx::textures_2d of Bindless.hlsli, which another texture can get once this one is destroyed */
		u32 Index() const;

#ifdef USE_IMGUI
		void* GetImGuiID() const;
#endif
	};
}