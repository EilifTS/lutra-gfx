#pragma once

#include "GraphicsContext.h"
#include "CommonStructs.h"
#include "InternalPtr.h"

namespace lgx
{
	class Texture3DInternal;

	struct Texture3DDescription
	{
		u32 width{};
		u32 height{};
		u32 depth{};
		TextureFormat format{ TextureFormat::RGBA8 };

		/* How many mips the texture has, at least one. CalculateMipCount gives the whole chain. */
		u32 mip_count{ 1 };

		/* Lets compute shaders write to the texture, which get a mip from StorageIndex. See TextureDescription for
		   the formats that support it. */
		bool storage{ false };
	};

	/* A 3D image that can be sampled in shaders, with mips, and written by compute shaders if it was created with storage.
	   Like every image in this library it stays in VK_IMAGE_LAYOUT_GENERAL, so the only synchronization needed is
	   CommandBuffer::Barrier. Its content is undefined until it has been written. */
	class Texture3D
	{
	public:
		Texture3D() = default;
		Texture3D(GraphicsContext& ctx, const Texture3DDescription& description);

		InternalPtr<Texture3DInternal> internal{};

		u32 Width() const;
		u32 Height() const;
		u32 Depth() const;
		u32 MipCount() const;
		TextureFormat Format() const;

		/* The index in lgx::textures_3d of Bindless.hlsli. The mip is picked in the shader with SampleLevel. Another texture can get the indices of
		   a texture once it is destroyed. */
		u32 Index() const;

		/* The index of a mip among the storage images of Bindless.hlsli, only for a texture created with storage */
		u32 StorageIndex(u32 mip) const;
	};
}
