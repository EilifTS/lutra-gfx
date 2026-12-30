#pragma once
#include <optional>
#include <string>
#include <vector>

#include "CommonStructs.h"
#include "Texture.h"
#include "InternalPtr.h"

namespace lgx
{
	class CommandBufferInternal;

	class Buffer;
	class GraphicsContext;
	class GraphicsPipeline;
	class ComputePipeline;
	class DepthStencilBuffer;
	class RenderTarget;
	class Texture3D;

	struct Color
	{
		float r{};
		float g{};
		float b{};
		float a{ 1.0f };
	};

	struct ColorTarget
	{
		TextureView view{};

		/* What the target is filled with first. Without it what is already there is kept. */
		std::optional<Color> clear_color{};
	};

	struct DepthTarget
	{
		TextureView view{};

		/* Like ColorTarget::clear_color. The greatest depth is the nearest, so 0 is the furthest away. */
		std::optional<float> clear_depth{};

		/* Keeps the depth as it is, so that shaders can read it while pipelines test it. The pipelines have to turn off
		   DSInfo::depth_write_enabled, and the depth can not be cleared. */
		bool is_read_only{ false };
	};

	struct RenderingDescription
	{
		/* Shaders write to them with SV_Target0, SV_Target1 and so on. Every GPU supports at least four. */
		std::vector<ColorTarget> color_targets{};

		/* Without a view there is no depth */
		DepthTarget depth_target{};

		/* The area that is rendered to, from the top left corner. It has to fit in every target. */
		u32 width{};
		u32 height{};
	};

	/* What a GpuTimer measured */
	struct GpuTime
	{
		std::string name{};
		double milliseconds{};
	};

	class CommandBuffer
	{
	public:
		CommandBuffer() = default;
		CommandBuffer(GraphicsContext& ctx);

		void BeginRendering(const RenderingDescription& description);
		void EndRendering();


		/* The shaders pick resources by index, see Bindless.hlsli. Give them the indices with PushConstants. */
		void BindPipeline(GraphicsPipeline& pipeline);
		void BindPipeline(ComputePipeline& pipeline);

		/* Copies size bytes to the buffer, starting dst_offset bytes into it */
		void ScheduleUpload(const void* src_ptr, u64 size, Buffer& dst_buffer, u64 dst_offset = 0);

		/* Uploads the texels of one mip, tightly packed with x first, then y, then z.
		   The size is that of the mip in TextureFormatSize(format) bytes per texel. */
		void ScheduleUpload(const void* src_ptr, Texture& dst_texture, u32 mip = 0);
		void ScheduleUpload(const void* src_ptr, Texture3D& dst_texture, u32 mip);

		/* Copies between two buffers on the GPU, which can be the same buffer if the ranges do not overlap.
		   Use Barrier with TransferSrc and TransferDst to wait for what wrote the source and what reads the destination. */
		void CopyBuffer(Buffer& src_buffer, Buffer& dst_buffer, u64 size, u64 src_offset = 0, u64 dst_offset = 0);

		/* Sets every 32 bit word of a range of a buffer to value. The offset and size have to be a multiple of four,
		   except that a size of whole_size takes everything to the end, rounded down to a multiple of four. */
		void FillBuffer(Buffer& buffer, u32 value, u64 offset = 0, u64 size = whole_size);

		/* Fills every mip after the first, each with the averages of the one before it. Counts as TransferDst for Barrier,
		   so the first mip can be uploaded right before it. The GPU has to be able to blit and filter the format. */
		void GenerateMips(Texture& texture);

		/* Sets the push constants of the bound pipeline, small values that the next draws and dispatches read without a
		   buffer. Meant for what changes from one dispatch to the next. Call it after BindPipeline, which resets them.
		   The offset and size are multiples of four and have to fit the push_constant_size of the pipeline. */
		void PushConstants(const void* data, u32 size, u32 offset = 0);

		/* Synchronizes access to a resource between what it was just used for and what it's
		   about to be used for - e.g. Barrier(rt, ResourceUsage::ColorAttachment,
		   ResourceUsage::ShaderRead) after rendering into a texture and before sampling it. */
		void Barrier(DepthStencilBuffer& depth_stencil_buffer, ResourceUsage prev_usage, ResourceUsage next_usage);
		void Barrier(RenderTarget& render_target, ResourceUsage prev_usage, ResourceUsage next_usage);
		/* These cover every mip */
		void Barrier(Texture& texture, ResourceUsage prev_usage, ResourceUsage next_usage);
		void Barrier(Texture3D& texture, ResourceUsage prev_usage, ResourceUsage next_usage);
		void Barrier(Buffer& buffer, ResourceUsage prev_usage, ResourceUsage next_usage);

		void Draw(u32 vertex_count, u32 instance_count);

		/* The buffer that the next DrawIndexed and DrawIndexedIndirect calls take their indices from, also after binding another pipeline */
		void BindIndexBuffer(Buffer& buffer, IndexFormat format);

		/* Like Draw, except that the vertex shader gets the values in the index buffer, from first_index on, as its
		   SV_VertexID. It reads the vertex itself from a storage buffer. */
		void DrawIndexed(u32 index_count, u32 instance_count, u32 first_index = 0);

		/* Draws draw_count times with the DrawIndexedArguments in the buffer, which follow each other from the offset on. A
		   compute shader can write them, to let the GPU decide what is drawn. Use Barrier with IndirectRead after that.
		   The offset is a multiple of four. */
		void DrawIndexedIndirect(Buffer& arguments, u32 draw_count, u64 offset = 0);

		void Dispatch(u32 x, u32 y, u32 z);

		void Reset();

		/* What each GpuTimer of the last finished submission measured, in the order that they started in. There are none if the
		   GPU can not measure time. For a command buffer of a FrameManager they are from the last time that it was used, some
		   frames ago. SubmitAndWait and Reset update them, so SubmitAndWait gives the times of what it submitted. */
		const std::vector<GpuTime>& GpuTimes() const;

		InternalPtr<CommandBufferInternal> internal{};
	};

	void SubmitAndWait(GraphicsContext& ctx, CommandBuffer& cmd_buf);

	/* Blocking GPU -> CPU readback, handy for tests/tools: submits its own one-off command
	   buffer and waits for it, then copies the result into dst_ptr. Not meant for per-frame
	   use - for that, schedule your own copy through a persistent CommandBuffer instead.
	   dst_ptr must point at a buffer at least `size` bytes for the Buffer overload, or at
	   least Width() * Height() * TextureFormatSize(Format()) bytes for the RenderTarget overload. */
	void Download(GraphicsContext& ctx, Buffer& src_buffer, void* dst_ptr, u64 size, u64 src_offset = 0);
	void Download(GraphicsContext& ctx, RenderTarget& src_render_target, void* dst_ptr);
	/* Reads one mip, tightly packed like ScheduleUpload takes it, so dst_ptr has to fit the whole mip */
	void Download(GraphicsContext& ctx, Texture& src_texture, void* dst_ptr, u32 mip = 0);
	void Download(GraphicsContext& ctx, Texture3D& src_texture, void* dst_ptr, u32 mip);
}