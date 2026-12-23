#pragma once
#include <vector>

#include <lutra-gfx/CommonStructs.h>
#include "VulkanHPP.h"
#include "GraphicsContextInternal.h"

namespace lgx
{
	struct MipmappedImageDescription
	{
		vk::ImageType type{};
		vk::Extent3D extent{};
		TextureFormat format{};
		u32 mip_count{};
		bool storage{};
		bool color_attachment{};
	};

	bool IsStorageSupported(GraphicsContextInternal& ctx, TextureFormat format);

	/* What Texture, Texture3D and RenderTarget have in common: an image with its views and indices */
	class MipmappedImage
	{
	public:
		MipmappedImage() {};

		/* The image can be used after the commands that are added to cmd_buf */
		MipmappedImage(GraphicsContextInternal& ctx, vk::CommandBuffer cmd_buf, const MipmappedImageDescription& description);

		vk::Extent3D MipExtent(u32 mip) const;

		/* How many bytes the texels of the mip take up when they are uploaded or downloaded */
		u64 MipByteSize(u32 mip) const;

		VMAImage vma_image{};
		TextureFormat format{};
		vk::Extent3D extent{};
		u32 mip_count{};

		/* Every mip, for sampling */
		vk::UniqueImageView view{};
		ResourceSlot sampled_slot{};

		/* One of each per mip, since a storage image can only be one mip. Empty for an image without storage. */
		std::vector<vk::UniqueImageView> mip_views{};
		std::vector<ResourceSlot> storage_slots{};
	};
}
