#include "TextureInternal.h"
#include "CommandBufferInternal.h"

#ifdef USE_IMGUI
#include <imgui.h>
#include <backends/imgui_impl_vulkan.h>
#endif

namespace lgx
{
	TextureInternal::TextureInternal(GraphicsContextInternal& ctx, const Image& initial_content)
	{
		CommandBufferInternal cmd_buf(ctx);
		create_image(ctx, *cmd_buf.cmd_buf, { .width = initial_content.Width(), .height = initial_content.Height(), .format = TextureFormat::RGBA8 });
		cmd_buf.ScheduleUpload(initial_content.GetDataPtr(), image, 0);
		SubmitAndWaitInternal(ctx, cmd_buf);
	}

	TextureInternal::TextureInternal(GraphicsContextInternal& ctx, const TextureDescription& description)
	{
		CommandBufferInternal cmd_buf(ctx);
		create_image(ctx, *cmd_buf.cmd_buf, description);
		SubmitAndWaitInternal(ctx, cmd_buf);
	}

	void TextureInternal::create_image(GraphicsContextInternal& ctx, vk::CommandBuffer cmd_buf, const TextureDescription& description)
	{
		image = MipmappedImage(ctx, cmd_buf, {
			.type = vk::ImageType::e2D,
			.extent = { description.width, description.height, 1 },
			.format = description.format,
			.mip_count = description.mip_count,
			.storage = description.storage,
		});

		/* Initialize ImGui resources, but only if ImGuiWrapper::Initialize() has actually run -
		   otherwise ImGui's Vulkan backend isn't set up and this would crash. */
#ifdef USE_IMGUI
		if (ImGui::GetCurrentContext() != nullptr)
		{
			const vk::SamplerCreateInfo sampler_info{
				.magFilter = vk::Filter::eNearest,
				.minFilter = vk::Filter::eNearest,
				.addressModeU = vk::SamplerAddressMode::eClampToEdge,
				.addressModeV = vk::SamplerAddressMode::eClampToEdge,
				.addressModeW = vk::SamplerAddressMode::eClampToEdge,
				.maxLod = vk::LodClampNone,
			};
			imgui_sampler = VkCheck(ctx.device->createSamplerUnique(sampler_info));

			imgui_set = ImGui_ImplVulkan_AddTexture(*imgui_sampler, *image.view, VK_IMAGE_LAYOUT_GENERAL);
		}
#endif
	}

	TextureInternal::~TextureInternal()
	{
#ifdef USE_IMGUI
		if (imgui_set != VK_NULL_HANDLE)
		{
			ImGui_ImplVulkan_RemoveTexture(imgui_set);
		}
#endif
	};
}
