#pragma once

#include "GraphicsContext.h"
#include "Image.h"
#include "CommonStructs.h"
#include "InternalPtr.h"

namespace lgx
{
	class TextureInternal;

	struct TextureDescription
	{
		u32 width{};
		u32 height{};
		TextureFormat format{ TextureFormat::RGBA8 };

		/* How many mips the texture has, at least one. CalculateMipCount gives the whole chain. */
		u32 mip_count{ 1 };

		/* Lets compute shaders write to the texture, which get a mip from StorageIndex.
		   The format has to support it on the GPU. RGBA8Srgb does not, and R8Unorm, R8Snorm, R16Float and RG16Float
		   only do on GPUs with extended storage image formats, nearly all of the desktop ones. */
		bool storage{ false };
	};

	/* A 2D image that can be sampled in shaders, with mips, and written by compute shaders if it was created with storage.
	   Like every image in this library it stays in VK_IMAGE_LAYOUT_GENERAL, so the only synchronization needed is
	   CommandBuffer::Barrier. */
	class Texture
	{
	public:
		Texture() = default;

		/* An RGBA8 texture with the content of the image, and no more mips */
		Texture(GraphicsContext& ctx, const Image& image);

		/* The content is undefined until it has been written */
		Texture(GraphicsContext& ctx, const TextureDescription& description);

		InternalPtr<TextureInternal> internal{};

		u32 Width() const;
		u32 Height() const;
		u32 MipCount() const;
		TextureFormat Format() const;

		/* The index in lgx::textures_2d of Bindless.hlsli, which another texture can get once this one is destroyed */
		u32 Index() const;

		/* The index of a mip among the storage images of Bindless.hlsli, only for a texture created with storage */
		u32 StorageIndex(u32 mip = 0) const;

#ifdef USE_IMGUI
		void* GetImGuiID() const;
#endif
	};
}