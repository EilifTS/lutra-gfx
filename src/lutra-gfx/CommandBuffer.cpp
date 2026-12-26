#include <lutra-gfx/CommandBuffer.h>
#include <lutra-gfx/Buffer.h>
#include <lutra-gfx/Texture.h>
#include <lutra-gfx/DepthStencilBuffer.h>
#include <lutra-gfx/RenderTarget.h>
#include <lutra-gfx/Texture3D.h>
#include <lutra-gfx/ComputePipeline.h>
#include "internal/GraphicsContextInternal.h"
#include "internal/CommandBufferInternal.h"
#include "internal/DepthStencilBufferInternal.h"
#include "internal/RenderTargetInternal.h"
#include "internal/Texture3DInternal.h"
#include "internal/ComputePipelineInternal.h"
#include "internal/MakeInternal.h"
#include <vector>

namespace lgx
{
	template struct InternalDeleter<CommandBufferInternal>;

	CommandBuffer::CommandBuffer(GraphicsContext& ctx)
	{
		internal = MakeInternal<CommandBufferInternal>(*ctx.internal);
	}

	void CommandBuffer::BeginRendering(const RenderingDescription& description) { internal->BeginRendering(description); }

	void CommandBuffer::EndRendering() { internal->EndRendering(); }

	void CommandBuffer::BindPipeline(GraphicsPipeline& pipeline) { internal->BindPipeline(*pipeline.internal); };
	void CommandBuffer::BindPipeline(ComputePipeline& pipeline) { internal->BindComputePipeline(*pipeline.internal); };

	void CommandBuffer::ScheduleUpload(const void* src_ptr, u64 size, Buffer& dst_buffer, u64 dst_offset) { internal->ScheduleUpload(src_ptr, size, *dst_buffer.internal, dst_offset); };
	void CommandBuffer::CopyBuffer(Buffer& src_buffer, Buffer& dst_buffer, u64 size, u64 src_offset, u64 dst_offset) { internal->CopyBuffer(*src_buffer.internal, *dst_buffer.internal, size, src_offset, dst_offset); };
	void CommandBuffer::FillBuffer(Buffer& buffer, u32 value, u64 offset, u64 size) { internal->FillBuffer(*buffer.internal, value, offset, size); };
	void CommandBuffer::PushConstants(const void* data, u32 size, u32 offset) { internal->PushConstants(data, size, offset); };
	void CommandBuffer::ScheduleUpload(const void* src_ptr, Texture& dst_texture, u32 mip) { internal->ScheduleUpload(src_ptr, dst_texture.internal->image, mip); };
	void CommandBuffer::ScheduleUpload(const void* src_ptr, Texture3D& dst_texture, u32 mip) { internal->ScheduleUpload(src_ptr, dst_texture.internal->image, mip); };
	void CommandBuffer::GenerateMips(Texture& texture) { internal->GenerateMips(texture.internal->image); };

	void CommandBuffer::Barrier(Texture& texture, ResourceUsage prev_usage, ResourceUsage next_usage)
	{
		internal->Barrier(texture.internal->image.vma_image.GetImage(), vk::ImageAspectFlagBits::eColor, prev_usage, next_usage, texture.internal->image.mip_count);
	}
	void CommandBuffer::Barrier(DepthStencilBuffer& depth_stencil_buffer, ResourceUsage prev_usage, ResourceUsage next_usage)
	{
		internal->Barrier(depth_stencil_buffer.internal->vma_image.GetImage(), vk::ImageAspectFlagBits::eDepth, prev_usage, next_usage);
	}
	void CommandBuffer::Barrier(RenderTarget& render_target, ResourceUsage prev_usage, ResourceUsage next_usage)
	{
		internal->Barrier(render_target.internal->image.vma_image.GetImage(), vk::ImageAspectFlagBits::eColor, prev_usage, next_usage);
	}
	void CommandBuffer::Barrier(Texture3D& texture, ResourceUsage prev_usage, ResourceUsage next_usage)
	{
		internal->Barrier(texture.internal->image.vma_image.GetImage(), vk::ImageAspectFlagBits::eColor, prev_usage, next_usage, texture.internal->image.mip_count);
	}
	void CommandBuffer::Barrier(Buffer& buffer, ResourceUsage prev_usage, ResourceUsage next_usage)
	{
		internal->Barrier(buffer.internal->buffer.GetBuffer(), prev_usage, next_usage);
	}

	void CommandBuffer::Draw(u32 vertex_count, u32 instance_count) { internal->Draw(vertex_count, instance_count); };
	void CommandBuffer::BindIndexBuffer(Buffer& buffer, IndexFormat format) { internal->BindIndexBuffer(*buffer.internal, format); };
	void CommandBuffer::DrawIndexed(u32 index_count, u32 instance_count, u32 first_index) { internal->DrawIndexed(index_count, instance_count, first_index); };
	void CommandBuffer::DrawIndexedIndirect(Buffer& arguments, u32 draw_count, u64 offset) { internal->DrawIndexedIndirect(*arguments.internal, draw_count, offset); };
	void CommandBuffer::Dispatch(u32 x, u32 y, u32 z) { internal->Dispatch(x, y, z); };

	void CommandBuffer::Reset() { internal->Reset(); };

	const std::vector<GpuTime>& CommandBuffer::GpuTimes() const { return internal->GpuTimes(); }

	void SubmitAndWait(GraphicsContext& ctx, CommandBuffer& cmd_buf)
	{
		SubmitAndWaitInternal(*ctx.internal, *cmd_buf.internal);
	}

	void Download(GraphicsContext& ctx, Buffer& src_buffer, void* dst_ptr, u64 size, u64 src_offset)
	{
		DownloadInternal(*ctx.internal, *src_buffer.internal, dst_ptr, size, src_offset);
	}

	void Download(GraphicsContext& ctx, Texture& src_texture, void* dst_ptr, u32 mip)
	{
		DownloadInternal(*ctx.internal, src_texture.internal->image, dst_ptr, mip);
	}

	void Download(GraphicsContext& ctx, RenderTarget& src_render_target, void* dst_ptr)
	{
		DownloadInternal(*ctx.internal, src_render_target.internal->image, dst_ptr, 0);
	}

	void Download(GraphicsContext& ctx, Texture3D& src_texture, void* dst_ptr, u32 mip)
	{
		DownloadInternal(*ctx.internal, src_texture.internal->image, dst_ptr, mip);
	}
}