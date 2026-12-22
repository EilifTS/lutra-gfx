#pragma once
#include <lutra-gfx/GraphicsContext.h>
#include "BufferMemoryAllocator.h"
#include "GraphicsContextInternal.h"
#include "GraphicsPipelineInternal.h"
#include "ComputePipelineInternal.h"
#include "BufferInternal.h"
#include "TextureInternal.h"
#include "RenderTargetInternal.h"
#include "Texture3DInternal.h"

namespace lgx
{
	class GraphicsPipeline;

	class CommandBufferInternal
	{
	public:
		CommandBufferInternal() {};
		CommandBufferInternal(GraphicsContextInternal& ctx);

		CommandBufferInternal(const CommandBufferInternal&) = delete;
		CommandBufferInternal(CommandBufferInternal&&) = default;
		CommandBufferInternal& operator=(const CommandBufferInternal&) = delete;
		CommandBufferInternal& operator=(CommandBufferInternal&&) = default;

		vk::UniqueCommandBuffer cmd_buf{};

		void BeginRendering(vk::ImageView color_view, vk::ImageView ds_view, u32 width, u32 height, bool clear);
		void EndRendering();

		void BindPipeline(GraphicsPipelineInternal& pipeline);
		void BindComputePipeline(ComputePipelineInternal& pipeline);

		void ScheduleUpload(const void* src_ptr, u64 size, BufferInternal& dst_buffer, u64 dst_offset);
		void CopyBuffer(BufferInternal& src_buffer, BufferInternal& dst_buffer, u64 size, u64 src_offset, u64 dst_offset);
		void FillBuffer(BufferInternal& buffer, u32 value, u64 offset, u64 size);
		void PushConstants(const void* data, u32 size, u32 offset);
		void ScheduleUpload(const void* src_ptr, TextureInternal& dst_texture);
		void ScheduleUpload(const void* src_ptr, Texture3DInternal& dst_texture, u32 mip);

		void Barrier(vk::Image image, vk::ImageAspectFlags aspect, ResourceUsage prev_usage, ResourceUsage next_usage, u32 level_count = 1);
		void Barrier(vk::Buffer buffer, ResourceUsage prev_usage, ResourceUsage next_usage);

		void Draw(u32 vertex_count, u32 instance_count);
		void Dispatch(u32 x, u32 y, u32 z);

		void Reset();

	private:
		GraphicsContextInternal* ctx{};

		BufferMemoryAllocator buffer_memory_allocator{};

		GraphicsPipelineInternal* bound_pipeline{};
		ComputePipelineInternal* bound_compute_pipeline{};
	};

	void SubmitAndWaitInternal(GraphicsContextInternal& ctx, CommandBufferInternal& cmd_buf);

	/* Blocking GPU -> CPU readback: submits its own one-off command buffer, waits for it to
	   complete, then copies the result into dst_ptr. Meant for tests/tools, not a hot path -
	   for per-frame work, schedule your own copy via a persistent CommandBuffer instead. */
	void DownloadInternal(GraphicsContextInternal& ctx, BufferInternal& src_buffer, void* dst_ptr, u64 size, u64 src_offset);
	void DownloadInternal(GraphicsContextInternal& ctx, TextureInternal& src_texture, void* dst_ptr);
	void DownloadInternal(GraphicsContextInternal& ctx, RenderTargetInternal& src_render_target, void* dst_ptr);
	void DownloadInternal(GraphicsContextInternal& ctx, Texture3DInternal& src_texture, void* dst_ptr, u32 mip);
}