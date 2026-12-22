#include <lutra-gfx/Native.h>
#include <lutra-gfx/Buffer.h>
#include <lutra-gfx/CommandBuffer.h>
#include <lutra-gfx/ComputePipeline.h>
#include <lutra-gfx/DepthStencilBuffer.h>
#include <lutra-gfx/GraphicsContext.h>
#include <lutra-gfx/GraphicsPipeline.h>
#include <lutra-gfx/RenderTarget.h>
#include <lutra-gfx/Texture.h>
#include <lutra-gfx/Texture3D.h>
#include "internal/CommandBufferInternal.h"
#include "internal/DepthStencilBufferInternal.h"

namespace lgx
{
	VkInstance GetVkInstance(const GraphicsContext& ctx) { return *ctx.internal->instance; }
	VkPhysicalDevice GetVkPhysicalDevice(const GraphicsContext& ctx) { return ctx.internal->physical_device; }
	VkDevice GetVkDevice(const GraphicsContext& ctx) { return *ctx.internal->device; }
	VkQueue GetVkQueue(const GraphicsContext& ctx) { return ctx.internal->queue; }
	u32 GetVkQueueFamilyIndex(const GraphicsContext& ctx) { return ctx.internal->queue_family_index; }

	VkCommandBuffer GetVkCommandBuffer(const CommandBuffer& cmd_buf) { return *cmd_buf.internal->cmd_buf; }

	VkBuffer GetVkBuffer(const Buffer& buffer) { return buffer.internal->buffer.GetBuffer(); }

	VkImage GetVkImage(const Texture& texture) { return texture.internal->vma_image.GetImage(); }
	VkImage GetVkImage(const Texture3D& texture) { return texture.internal->vma_image.GetImage(); }
	VkImage GetVkImage(const RenderTarget& render_target) { return render_target.internal->vma_image.GetImage(); }
	VkImage GetVkImage(const DepthStencilBuffer& depth_stencil_buffer) { return depth_stencil_buffer.internal->vma_image.GetImage(); }
	VkImageView GetVkImageView(TextureView view) { return static_cast<VkImageView>(view); }

	VkPipeline GetVkPipeline(const GraphicsPipeline& pipeline) { return pipeline.internal->GetPipeline(); }
	VkPipeline GetVkPipeline(const ComputePipeline& pipeline) { return pipeline.internal->GetPipeline(); }
	VkPipelineLayout GetVkPipelineLayout(const GraphicsPipeline& pipeline) { return pipeline.internal->GetPipelineLayout(); }
	VkPipelineLayout GetVkPipelineLayout(const ComputePipeline& pipeline) { return pipeline.internal->GetPipelineLayout(); }
}
