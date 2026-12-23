#include "MipmappedImage.h"
#include "CommonHelpers.h"

namespace lgx
{
	static vk::UniqueImageView create_view(vk::Device dev, vk::Image image, vk::ImageType type, vk::Format format, u32 base_mip, u32 level_count)
	{
		const vk::ImageViewCreateInfo view_info{
			.image = image,
			.viewType = type == vk::ImageType::e3D ? vk::ImageViewType::e3D : vk::ImageViewType::e2D,
			.format = format,
			.components = {},
			.subresourceRange = {
				.aspectMask = vk::ImageAspectFlagBits::eColor,
				.baseMipLevel = base_mip,
				.levelCount = level_count,
				.baseArrayLayer = 0,
				.layerCount = 1,
			}
		};
		return VkCheck(dev.createImageViewUnique(view_info));
	}

	static vk::FormatFeatureFlags get_supported_features(GraphicsContextInternal& ctx, TextureFormat format)
	{
		return ctx.physical_device.getFormatProperties(convert_texture_format(format)).optimalTilingFeatures;
	}

	static void require_feature(GraphicsContextInternal& ctx, TextureFormat format, vk::FormatFeatureFlagBits feature, const char* use)
	{
		if (!(get_supported_features(ctx, format) & feature))
		{
			FatalError(std::string("The GPU does not support ") + use + " textures with the format " + vk::to_string(convert_texture_format(format)));
		}
	}

	bool IsStorageSupported(GraphicsContextInternal& ctx, TextureFormat format)
	{
		return static_cast<bool>(get_supported_features(ctx, format) & vk::FormatFeatureFlagBits::eStorageImage);
	}

	MipmappedImage::MipmappedImage(GraphicsContextInternal& ctx, vk::CommandBuffer cmd_buf, const MipmappedImageDescription& description)
		: format(description.format), extent(description.extent), mip_count(description.mip_count)
	{
		assert(extent.width > 0 && extent.height > 0 && extent.depth > 0);
		assert(mip_count >= 1 && mip_count <= CalculateMipCount(extent.width, extent.height, extent.depth));

		const vk::Format vk_format = convert_texture_format(format);

		vk::ImageUsageFlags usage = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst;
		require_feature(ctx, format, vk::FormatFeatureFlagBits::eSampledImage, "sampling");
		if (description.storage)
		{
			usage |= vk::ImageUsageFlagBits::eStorage;
			require_feature(ctx, format, vk::FormatFeatureFlagBits::eStorageImage, "compute shaders that write to");
		}
		if (description.color_attachment)
		{
			usage |= vk::ImageUsageFlagBits::eColorAttachment;
			require_feature(ctx, format, vk::FormatFeatureFlagBits::eColorAttachment, "rendering to");
		}

		VmaAllocationCreateInfo vma_info{};
		vma_info.usage = VMA_MEMORY_USAGE_AUTO;

		const vk::ImageCreateInfo image_info{
			.imageType = description.type,
			.format = vk_format,
			.extent = extent,
			.mipLevels = mip_count,
			.arrayLayers = 1,
			.samples = vk::SampleCountFlagBits::e1,
			.tiling = vk::ImageTiling::eOptimal,
			.usage = usage,
			.sharingMode = vk::SharingMode::eExclusive,
			.initialLayout = vk::ImageLayout::eUndefined,
		};
		vma_image = VMACreateImage(ctx.vma_allocator, &image_info, &vma_info, nullptr);

		view = create_view(*ctx.device, vma_image.GetImage(), description.type, vk_format, 0, mip_count);
		sampled_slot = ctx.resource_table->AddSampledImage(*view);
		if (description.storage)
		{
			for (u32 mip = 0; mip < mip_count; mip++)
			{
				mip_views.push_back(create_view(*ctx.device, vma_image.GetImage(), description.type, vk_format, mip, 1));
				storage_slots.push_back(ctx.resource_table->AddStorageImage(*mip_views.back()));
			}
		}

		/* Like every image in this library it stays in General, so it can be used for anything without transitions */
		change_layout(cmd_buf, vma_image.GetImage(), vk::ImageLayout::eUndefined, vk::ImageLayout::eGeneral, vk::ImageAspectFlagBits::eColor, mip_count);
	}

	vk::Extent3D MipmappedImage::MipExtent(u32 mip) const
	{
		assert(mip < mip_count);
		return { CalculateMipSize(extent.width, mip), CalculateMipSize(extent.height, mip), CalculateMipSize(extent.depth, mip) };
	}

	u64 MipmappedImage::MipByteSize(u32 mip) const
	{
		const vk::Extent3D mip_extent = MipExtent(mip);
		return u64(mip_extent.width) * mip_extent.height * mip_extent.depth * TextureFormatSize(format);
	}
}
