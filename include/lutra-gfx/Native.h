#pragma once
/* Access to the Vulkan handles behind the library's objects, for what the library does not wrap itself. This is the
   only public header that needs Vulkan, link to the CMake target lutra-gfx-native to use it.

   The Vulkan functions come from volk and can be called once a GraphicsContext has been created. Do not link to the
   Vulkan loader yourself, its functions have the same names as volk's function pointers.

   The objects still own their handles, so do not destroy them, and do not use them after the object is gone. */
#include <volk.h>

#include "CommonStructs.h"

namespace lgx
{
	class Buffer;
	class CommandBuffer;
	class ComputePipeline;
	class DepthStencilBuffer;
	class GraphicsContext;
	class GraphicsPipeline;
	class RenderTarget;
	class Texture;
	class Texture3D;

	VkInstance GetVkInstance(const GraphicsContext& ctx);
	VkPhysicalDevice GetVkPhysicalDevice(const GraphicsContext& ctx);
	VkDevice GetVkDevice(const GraphicsContext& ctx);

	/* The one queue that everything is submitted to */
	VkQueue GetVkQueue(const GraphicsContext& ctx);
	u32 GetVkQueueFamilyIndex(const GraphicsContext& ctx);

	/* The command buffer is already recording. The library keeps track of what it has bound, so after binding a
	   pipeline or descriptor sets yourself, call CommandBuffer::BindPipeline before the next Draw or Dispatch. */
	VkCommandBuffer GetVkCommandBuffer(const CommandBuffer& cmd_buf);

	VkBuffer GetVkBuffer(const Buffer& buffer);

	/* Images are always in VK_IMAGE_LAYOUT_GENERAL, and have to be left in it */
	VkImage GetVkImage(const Texture& texture);
	VkImage GetVkImage(const Texture3D& texture);
	VkImage GetVkImage(const RenderTarget& render_target);
	VkImage GetVkImage(const DepthStencilBuffer& depth_stencil_buffer);
	VkImageView GetVkImageView(TextureView view);

	VkPipeline GetVkPipeline(const GraphicsPipeline& pipeline);
	VkPipeline GetVkPipeline(const ComputePipeline& pipeline);
	VkPipelineLayout GetVkPipelineLayout(const GraphicsPipeline& pipeline);
	VkPipelineLayout GetVkPipelineLayout(const ComputePipeline& pipeline);
}
