#include "CommandBufferInternal.h"
#include "GraphicsPipelineInternal.h"
#include "BufferInternal.h"
#include "CommonHelpers.h"

namespace lgx
{
	static constexpr u64 chunk_size = 10 * 1024 * 1024; /* 10MB */

	static void buffer_barrier(vk::CommandBuffer cmd_buf, vk::Buffer buffer, u64 offset, u64 size, vk::PipelineStageFlags src_stage, vk::PipelineStageFlags dst_stage, vk::AccessFlags src_access, vk::AccessFlags dst_access)
	{
		const vk::BufferMemoryBarrier buffer_barrier{
			.srcAccessMask = src_access,
			.dstAccessMask = dst_access,
			.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
			.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
			.buffer = buffer,
			.offset = offset,
			.size = size,
		};

		cmd_buf.pipelineBarrier(
			src_stage,
			dst_stage,
			vk::DependencyFlagBits::eByRegion,
			{},
			buffer_barrier,
			{}
		);
	}

	struct ResourceUsageInfo
	{
		vk::PipelineStageFlags stage;
		vk::AccessFlags access;
	};

	static ResourceUsageInfo GetResourceUsageInfo(ResourceUsage usage)
	{
		constexpr vk::PipelineStageFlags shader_stages = vk::PipelineStageFlagBits::eVertexShader | vk::PipelineStageFlagBits::eFragmentShader | vk::PipelineStageFlagBits::eComputeShader;
		switch (usage)
		{
		case ResourceUsage::ColorAttachment:
			return { vk::PipelineStageFlagBits::eColorAttachmentOutput, vk::AccessFlagBits::eColorAttachmentRead | vk::AccessFlagBits::eColorAttachmentWrite };
		case ResourceUsage::DepthAttachment:
			return { vk::PipelineStageFlagBits::eEarlyFragmentTests | vk::PipelineStageFlagBits::eLateFragmentTests, vk::AccessFlagBits::eDepthStencilAttachmentRead | vk::AccessFlagBits::eDepthStencilAttachmentWrite };
		case ResourceUsage::DepthRead:
			return {
				vk::PipelineStageFlagBits::eEarlyFragmentTests | vk::PipelineStageFlagBits::eLateFragmentTests | shader_stages,
				vk::AccessFlagBits::eDepthStencilAttachmentRead | vk::AccessFlagBits::eShaderRead,
			};
		case ResourceUsage::IndexRead:
			return { vk::PipelineStageFlagBits::eVertexInput, vk::AccessFlagBits::eIndexRead };
		case ResourceUsage::IndirectRead:
			return { vk::PipelineStageFlagBits::eDrawIndirect, vk::AccessFlagBits::eIndirectCommandRead };
		case ResourceUsage::ShaderRead:
			return { shader_stages, vk::AccessFlagBits::eShaderRead };
		case ResourceUsage::ComputeWrite:
			return { vk::PipelineStageFlagBits::eComputeShader, vk::AccessFlagBits::eShaderWrite };
		case ResourceUsage::ComputeReadWrite:
			return { vk::PipelineStageFlagBits::eComputeShader, vk::AccessFlagBits::eShaderRead | vk::AccessFlagBits::eShaderWrite };
		case ResourceUsage::TransferSrc:
			return { vk::PipelineStageFlagBits::eTransfer, vk::AccessFlagBits::eTransferRead };
		case ResourceUsage::TransferDst:
			return { vk::PipelineStageFlagBits::eTransfer, vk::AccessFlagBits::eTransferWrite };
		}
		assert(0);
		return {};
	}

	static vk::ImageSubresourceLayers color_mip(u32 mip)
	{
		return {
			.aspectMask = vk::ImageAspectFlagBits::eColor,
			.mipLevel = mip,
			.baseArrayLayer = 0,
			.layerCount = 1,
		};
	}

	static vk::Offset3D end_offset(vk::Extent3D extent)
	{
		return { static_cast<int32_t>(extent.width), static_cast<int32_t>(extent.height), static_cast<int32_t>(extent.depth) };
	}

	CommandBufferInternal::CommandBufferInternal(GraphicsContextInternal& ctx)
		: ctx(&ctx), buffer_memory_allocator(ctx, chunk_size), timestamp_queries(ctx)
	{
		/* Create command buffer */
		const vk::CommandBufferAllocateInfo allocate_info{
			.commandPool = *ctx.cmd_pool,
			.level = vk::CommandBufferLevel::ePrimary,
			.commandBufferCount = 1,
		};
		cmd_buf = std::move(VkCheck(ctx.device->allocateCommandBuffersUnique(allocate_info))[0]);

		/* Begin command buffer */
		const vk::CommandBufferBeginInfo begin_info{
			.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit,
		};

		VkCheck(cmd_buf->begin(begin_info));
	}

	static vk::ImageView to_vk_view(TextureView view)
	{
		return *reinterpret_cast<vk::ImageView*>(&view);
	}

	static vk::RenderingAttachmentInfo describe_color_attachment(const ColorTarget& target)
	{
		const Color color = target.clear_color.value_or(Color{});
		return {
			.imageView = to_vk_view(target.view),
			.imageLayout = vk::ImageLayout::eGeneral,
			.loadOp = target.clear_color ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad,
			.storeOp = vk::AttachmentStoreOp::eStore,
			.clearValue = { .color = { .float32 = std::array<float, 4>{ color.r, color.g, color.b, color.a } } },
		};
	}

	static vk::RenderingAttachmentInfo describe_depth_attachment(const DepthTarget& target)
	{
		assert(!target.is_read_only || !target.clear_depth);

		/* Storing counts as a write, even if the content is the same */
		const vk::AttachmentStoreOp store_op = target.is_read_only ? vk::AttachmentStoreOp::eNone : vk::AttachmentStoreOp::eStore;
		return {
			.imageView = to_vk_view(target.view),
			.imageLayout = vk::ImageLayout::eGeneral,
			.loadOp = target.clear_depth ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad,
			.storeOp = store_op,
			.clearValue = { .depthStencil = { .depth = target.clear_depth.value_or(0.0f) } },
		};
	}

	void CommandBufferInternal::BeginRendering(const RenderingDescription& description)
	{
		const u32 width = description.width;
		const u32 height = description.height;

		std::vector<vk::RenderingAttachmentInfo> color_attachment_infos{};
		for (const ColorTarget& color_target : description.color_targets)
		{
			color_attachment_infos.push_back(describe_color_attachment(color_target));
		}
		const vk::RenderingAttachmentInfo depth_attachment_info = describe_depth_attachment(description.depth_target);

		const vk::RenderingInfo rendering_info{
			.renderArea = { 0, 0, width, height},
			.layerCount = 1,
			.colorAttachmentCount = static_cast<u32>(color_attachment_infos.size()),
			.pColorAttachments = color_attachment_infos.data(),
			.pDepthAttachment = description.depth_target.view == nullptr ? nullptr : &depth_attachment_info,
		};

		cmd_buf->beginRendering(rendering_info);

		const vk::Viewport viewport{
			.x = 0.0f,
			.y = 0.0f,
			.width = static_cast<float>(width),
			.height = static_cast<float>(height),
			.minDepth = 0.0f,
			.maxDepth = 1.0f,
		};

		const vk::Rect2D scissor{
			.offset = { 0, 0 },
			.extent = { width, height },
		};

		cmd_buf->setViewport(0, viewport);
		cmd_buf->setScissor(0, scissor);
	}

	void CommandBufferInternal::EndRendering()
	{
		cmd_buf->endRendering();
	}

	void CommandBufferInternal::BindPipeline(GraphicsPipelineInternal& pipeline)
	{
		bound_pipeline = &pipeline;
		bound_compute_pipeline = nullptr;
		cmd_buf->bindPipeline(vk::PipelineBindPoint::eGraphics, pipeline.GetPipeline());
		cmd_buf->bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipeline.GetPipelineLayout(), 0, ctx->resource_table->GetSet(), {});
	}

	void CommandBufferInternal::BindComputePipeline(ComputePipelineInternal& pipeline)
	{
		bound_compute_pipeline = &pipeline;
		bound_pipeline = nullptr;
		cmd_buf->bindPipeline(vk::PipelineBindPoint::eCompute, pipeline.GetPipeline());
		cmd_buf->bindDescriptorSets(vk::PipelineBindPoint::eCompute, pipeline.GetPipelineLayout(), 0, ctx->resource_table->GetSet(), {});
	}

	void CommandBufferInternal::ScheduleUpload(const void* src_ptr, u64 size, BufferInternal& dst_buffer, u64 dst_offset)
	{
		assert(dst_offset + size <= dst_buffer.Size());

		/* Allocate */
		BufferMemoryAllocation allocation = buffer_memory_allocator.Alloc(*ctx, size, 1);

		/* CPU -> GPU Copy */
		std::memcpy(allocation.ptr, src_ptr, size);

		/* Flush */
		VkCheck(vmaFlushAllocation(ctx->vma_allocator, allocation.vma_allocation, allocation.offset, allocation.size));

		/* Barrier */
		buffer_barrier(*cmd_buf, allocation.buffer, allocation.offset, allocation.size, vk::PipelineStageFlagBits::eHost, vk::PipelineStageFlagBits::eTransfer, vk::AccessFlagBits::eHostWrite, vk::AccessFlagBits::eTransferRead);

		/* GPU -> GPU COPY */
		const vk::BufferCopy buffer_copy{
			.srcOffset = allocation.offset,
			.dstOffset = dst_offset,
			.size = size,
		};

		cmd_buf->copyBuffer(allocation.buffer, dst_buffer.buffer.GetBuffer(), buffer_copy);
	}

	void CommandBufferInternal::CopyBuffer(BufferInternal& src_buffer, BufferInternal& dst_buffer, u64 size, u64 src_offset, u64 dst_offset)
	{
		assert(src_offset + size <= src_buffer.Size());
		assert(dst_offset + size <= dst_buffer.Size());

		const vk::BufferCopy buffer_copy{
			.srcOffset = src_offset,
			.dstOffset = dst_offset,
			.size = size,
		};
		cmd_buf->copyBuffer(src_buffer.buffer.GetBuffer(), dst_buffer.buffer.GetBuffer(), buffer_copy);
	}

	void CommandBufferInternal::FillBuffer(BufferInternal& buffer, u32 value, u64 offset, u64 size)
	{
		assert(offset % 4 == 0 && (size == whole_size || size % 4 == 0));
		assert(size == whole_size ? offset <= buffer.Size() : offset + size <= buffer.Size());

		cmd_buf->fillBuffer(buffer.buffer.GetBuffer(), offset, size == whole_size ? vk::WholeSize : size, value);
	}

	void CommandBufferInternal::PushConstants(const void* data, u32 size, u32 offset)
	{
		assert(size % 4 == 0 && offset % 4 == 0);

		if (bound_compute_pipeline != nullptr)
		{
			assert(offset + size <= bound_compute_pipeline->GetPushConstantSize());
			cmd_buf->pushConstants(bound_compute_pipeline->GetPipelineLayout(), vk::ShaderStageFlagBits::eCompute, offset, size, data);
		}
		else
		{
			assert(bound_pipeline != nullptr);
			assert(offset + size <= bound_pipeline->GetPushConstantSize());
			cmd_buf->pushConstants(bound_pipeline->GetPipelineLayout(), vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment, offset, size, data);
		}
	}

	void CommandBufferInternal::ScheduleUpload(const void* src_ptr, MipmappedImage& dst_image, u32 mip)
	{
		const u64 buffer_size = dst_image.MipByteSize(mip);

		/* The offset of a buffer an image is copied from has to be a multiple of the texel size, and of four */
		constexpr u64 largest_texel_size = 16;
		BufferMemoryAllocation allocation = buffer_memory_allocator.Alloc(*ctx, buffer_size, largest_texel_size);

		std::memcpy(allocation.ptr, src_ptr, buffer_size);

		VkCheck(vmaFlushAllocation(ctx->vma_allocator, allocation.vma_allocation, allocation.offset, allocation.size));

		buffer_barrier(*cmd_buf, allocation.buffer, allocation.offset, allocation.size, vk::PipelineStageFlagBits::eHost, vk::PipelineStageFlagBits::eTransfer, vk::AccessFlagBits::eHostWrite, vk::AccessFlagBits::eTransferRead);

		const vk::BufferImageCopy buffer_image_copy{
			.bufferOffset = allocation.offset,
			.imageSubresource = color_mip(mip),
			.imageExtent = dst_image.MipExtent(mip),
		};

		cmd_buf->copyBufferToImage(allocation.buffer, dst_image.vma_image.GetImage(), vk::ImageLayout::eGeneral, buffer_image_copy);
	}

	void CommandBufferInternal::GenerateMips(MipmappedImage& image)
	{
		const vk::Format format = convert_texture_format(image.format);
		constexpr vk::FormatFeatureFlags needed_features = vk::FormatFeatureFlagBits::eBlitSrc | vk::FormatFeatureFlagBits::eBlitDst | vk::FormatFeatureFlagBits::eSampledImageFilterLinear;
		const vk::FormatFeatureFlags supported_features = ctx->physical_device.getFormatProperties(format).optimalTilingFeatures;
		if ((supported_features & needed_features) != needed_features)
		{
			FatalError("The GPU can not generate mips of textures with the format " + vk::to_string(format));
		}

		const vk::Image vk_image = image.vma_image.GetImage();
		for (u32 mip = 1; mip < image.mip_count; mip++)
		{
			const u32 larger_mip = mip - 1;
			Barrier(vk_image, vk::ImageAspectFlagBits::eColor, ResourceUsage::TransferDst, ResourceUsage::TransferSrc, 1, larger_mip);

			const vk::ImageBlit blit{
				.srcSubresource = color_mip(larger_mip),
				.srcOffsets = { { vk::Offset3D{}, end_offset(image.MipExtent(larger_mip)) } },
				.dstSubresource = color_mip(mip),
				.dstOffsets = { { vk::Offset3D{}, end_offset(image.MipExtent(mip)) } },
			};
			cmd_buf->blitImage(vk_image, vk::ImageLayout::eGeneral, vk_image, vk::ImageLayout::eGeneral, blit, vk::Filter::eLinear);
		}
	}

	void CommandBufferInternal::Barrier(vk::Image image, vk::ImageAspectFlags aspect, ResourceUsage prev_usage, ResourceUsage next_usage, u32 level_count, u32 base_mip)
	{
		const ResourceUsageInfo prev_info = GetResourceUsageInfo(prev_usage);
		const ResourceUsageInfo next_info = GetResourceUsageInfo(next_usage);

		const vk::ImageSubresourceRange range{
			.aspectMask = aspect,
			.baseMipLevel = base_mip,
			.levelCount = level_count,
			.baseArrayLayer = 0,
			.layerCount = 1,
		};

		/* Every image in this library stays in eGeneral permanently, so this is purely an
		   access-mask/stage barrier - there's no layout to transition. */
		const vk::ImageMemoryBarrier barrier{
			.srcAccessMask = prev_info.access,
			.dstAccessMask = next_info.access,
			.oldLayout = vk::ImageLayout::eGeneral,
			.newLayout = vk::ImageLayout::eGeneral,
			.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
			.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
			.image = image,
			.subresourceRange = range,
		};

		cmd_buf->pipelineBarrier(prev_info.stage, next_info.stage, vk::DependencyFlagBits::eByRegion, {}, {}, barrier);
	}

	void CommandBufferInternal::Barrier(vk::Buffer buffer, ResourceUsage prev_usage, ResourceUsage next_usage)
	{
		const ResourceUsageInfo prev_info = GetResourceUsageInfo(prev_usage);
		const ResourceUsageInfo next_info = GetResourceUsageInfo(next_usage);

		buffer_barrier(*cmd_buf, buffer, 0, VK_WHOLE_SIZE, prev_info.stage, next_info.stage, prev_info.access, next_info.access);
	}

	void CommandBufferInternal::Draw(u32 vertex_count, u32 instance_count)
	{
		assert(bound_pipeline != nullptr);

		cmd_buf->draw(vertex_count, instance_count, 0, 0);
	}

	void CommandBufferInternal::BindIndexBuffer(BufferInternal& buffer, IndexFormat format)
	{
		const bool is_16_bit = format == IndexFormat::U16;
		bound_index_count = buffer.Size() / (is_16_bit ? sizeof(uint16_t) : sizeof(uint32_t));
		cmd_buf->bindIndexBuffer(buffer.buffer.GetBuffer(), 0, is_16_bit ? vk::IndexType::eUint16 : vk::IndexType::eUint32);
	}

	void CommandBufferInternal::DrawIndexed(u32 index_count, u32 instance_count, u32 first_index)
	{
		assert(bound_pipeline != nullptr);
		assert(u64(first_index) + index_count <= bound_index_count);

		cmd_buf->drawIndexed(index_count, instance_count, first_index, 0, 0);
	}

	void CommandBufferInternal::DrawIndexedIndirect(BufferInternal& arguments, u32 draw_count, u64 offset)
	{
		assert(bound_pipeline != nullptr);
		assert(bound_index_count > 0);
		assert(offset % 4 == 0 && offset + draw_count * sizeof(DrawIndexedArguments) <= arguments.Size());
		assert(draw_count <= ctx->limits.maxDrawIndirectCount);

		cmd_buf->drawIndexedIndirect(arguments.buffer.GetBuffer(), offset, draw_count, sizeof(DrawIndexedArguments));
	}

	void CommandBufferInternal::Dispatch(u32 x, u32 y, u32 z)
	{
		assert(bound_compute_pipeline != nullptr);

		cmd_buf->dispatch(x, y, z);
	}

	u32 CommandBufferInternal::StartTimer(const char* name)
	{
		return timestamp_queries.Start(*cmd_buf, name);
	}

	void CommandBufferInternal::StopTimer(u32 timer)
	{
		timestamp_queries.Stop(*cmd_buf, timer);
	}

	void CommandBufferInternal::End()
	{
		timestamp_queries.SetSubmitted();
		VkCheck(cmd_buf->end());
	}

	void CommandBufferInternal::ReadGpuTimes()
	{
		timestamp_queries.ReadTimes();
	}

	void CommandBufferInternal::Reset()
	{
		timestamp_queries.ReadTimes();
		timestamp_queries.Clear();
		buffer_memory_allocator.Reset(*ctx);
		bound_index_count = 0;
		VkCheck(cmd_buf->reset(vk::CommandBufferResetFlagBits::eReleaseResources));

		/* Begin command buffer */
		const vk::CommandBufferBeginInfo begin_info{
			.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit,
		};

		VkCheck(cmd_buf->begin(begin_info));
	}

	void SubmitAndWaitInternal(GraphicsContextInternal& ctx, CommandBufferInternal& cmd_buf)
	{
		vk::UniqueFence fence = VkCheck(ctx.device->createFenceUnique({}));

		/* Submit command buffer */
		cmd_buf.End();

		const vk::PipelineStageFlags wait_stage = vk::PipelineStageFlagBits::eNone;

		const vk::SubmitInfo submit_info{
			.pWaitDstStageMask = &wait_stage,
			.commandBufferCount = 1,
			.pCommandBuffers = &cmd_buf.cmd_buf.get(),
		};
		VkCheck(ctx.queue.submit(submit_info, *fence));

		VkCheck(ctx.device->waitForFences(fence.get(), true, UINT64_MAX));
		cmd_buf.ReadGpuTimes();
	}

	void DownloadInternal(GraphicsContextInternal& ctx, BufferInternal& src_buffer, void* dst_ptr, u64 size, u64 src_offset)
	{
		assert(src_offset + size <= src_buffer.Size());

		/* Temporary, host-readable staging buffer to copy the GPU data into */
		BufferInternal staging_buffer(ctx, size, vk::BufferUsageFlagBits::eTransferDst, VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT);

		CommandBufferInternal cmd_buf(ctx);

		/* Make sure any prior writes to src_buffer are visible to the copy below */
		buffer_barrier(*cmd_buf.cmd_buf, src_buffer.buffer.GetBuffer(), src_offset, size, vk::PipelineStageFlagBits::eAllCommands, vk::PipelineStageFlagBits::eTransfer, vk::AccessFlagBits::eMemoryWrite, vk::AccessFlagBits::eTransferRead);

		const vk::BufferCopy buffer_copy{
			.srcOffset = src_offset,
			.dstOffset = 0,
			.size = size,
		};
		cmd_buf.cmd_buf->copyBuffer(src_buffer.buffer.GetBuffer(), staging_buffer.buffer.GetBuffer(), buffer_copy);

		SubmitAndWaitInternal(ctx, cmd_buf);

		/* CPU read: invalidate first in case the staging memory ended up non-coherent */
		void* mapped_ptr = staging_buffer.Map(*ctx.device);
		VkCheck(vmaInvalidateAllocation(ctx.vma_allocator, staging_buffer.buffer.GetAllocation(), 0, size));
		std::memcpy(dst_ptr, mapped_ptr, size);
		staging_buffer.Unmap(*ctx.device);
	}

	static void download_color_mip(GraphicsContextInternal& ctx, vk::Image image, u32 mip, vk::Extent3D mip_extent, u64 size, void* dst_ptr)
	{
		/* Temporary, host-readable staging buffer to copy the GPU data into */
		BufferInternal staging_buffer(ctx, size, vk::BufferUsageFlagBits::eTransferDst, VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT);

		CommandBufferInternal cmd_buf(ctx);

		/* Make sure any prior writes to the image are visible to the copy below. These images
		   always sit in eGeneral, so this is purely an access-mask barrier. */
		const vk::ImageSubresourceRange range{
			.aspectMask = vk::ImageAspectFlagBits::eColor,
			.baseMipLevel = mip,
			.levelCount = 1,
			.baseArrayLayer = 0,
			.layerCount = 1,
		};
		const vk::ImageMemoryBarrier pre_copy_barrier{
			.srcAccessMask = vk::AccessFlagBits::eMemoryWrite,
			.dstAccessMask = vk::AccessFlagBits::eTransferRead,
			.oldLayout = vk::ImageLayout::eGeneral,
			.newLayout = vk::ImageLayout::eGeneral,
			.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
			.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
			.image = image,
			.subresourceRange = range,
		};
		cmd_buf.cmd_buf->pipelineBarrier(vk::PipelineStageFlagBits::eAllCommands, vk::PipelineStageFlagBits::eTransfer, vk::DependencyFlagBits::eByRegion, {}, {}, pre_copy_barrier);

		const vk::BufferImageCopy buffer_image_copy{
			.bufferOffset = 0,
			.imageSubresource = color_mip(mip),
			.imageExtent = mip_extent,
		};
		cmd_buf.cmd_buf->copyImageToBuffer(image, vk::ImageLayout::eGeneral, staging_buffer.buffer.GetBuffer(), buffer_image_copy);

		SubmitAndWaitInternal(ctx, cmd_buf);

		void* mapped_ptr = staging_buffer.Map(*ctx.device);
		VkCheck(vmaInvalidateAllocation(ctx.vma_allocator, staging_buffer.buffer.GetAllocation(), 0, size));
		std::memcpy(dst_ptr, mapped_ptr, size);
		staging_buffer.Unmap(*ctx.device);
	}

	void DownloadInternal(GraphicsContextInternal& ctx, MipmappedImage& src_image, void* dst_ptr, u32 mip)
	{
		download_color_mip(ctx, src_image.vma_image.GetImage(), mip, src_image.MipExtent(mip), src_image.MipByteSize(mip), dst_ptr);
	}
}
