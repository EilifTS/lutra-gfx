#include "RenderTargetInternal.h"
#include "CommandBufferInternal.h"

#ifdef USE_IMGUI
#include <imgui.h>
#include <backends/imgui_impl_vulkan.h>
#endif

namespace lgx
{
	RenderTargetInternal::RenderTargetInternal(GraphicsContextInternal& ctx, u32 width, u32 height, TextureFormat format)
	{
		CommandBufferInternal cmd_buf(ctx);
		image = MipmappedImage(ctx, *cmd_buf.cmd_buf, {
			.type = vk::ImageType::e2D,
			.extent = { width, height, 1 },
			.format = format,
			.mip_count = 1,
			.storage = IsStorageSupported(ctx, format),
			.color_attachment = true,
		});
		SubmitAndWaitInternal(ctx, cmd_buf);

		/* Initialize ImGui resources (so a render target can be previewed like any texture),
		   but only if ImGuiWrapper::Initialize() has actually run - otherwise ImGui's Vulkan
		   backend isn't set up and this would crash. */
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

	RenderTargetInternal::~RenderTargetInternal()
	{
#ifdef USE_IMGUI
		if (imgui_set != VK_NULL_HANDLE)
		{
			ImGui_ImplVulkan_RemoveTexture(imgui_set);
		}
#endif
	};
}
