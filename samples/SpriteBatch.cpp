#include "SpriteBatch.h"

namespace lgx
{
	static constexpr u32 max_sprites_per_batch = 10000;

	SpriteBatch::SpriteBatch(GraphicsContext& ctx)
	{
		this->ctx = &ctx;

		sprite_buffer = Buffer(ctx, max_sprites_per_batch * sizeof(SpriteInternal), BufferType::StorageBuffer);

		ds_buffer = DepthStencilBuffer(ctx, 800, 600, DepthStencilFormat::D32);

		/* Create graphics pipeline */
		GraphicsPipelineInfo pipeline_info{};
		pipeline_info.vs_name = "shaders/SpriteBatchShader.vert.spv";
		pipeline_info.ps_name = "shaders/SpriteBatchShader.frag.spv";
		pipeline_info.ds_info.depth_enabled = true;
		pipeline_info.ds_info.ds_format = DepthStencilFormat::D32;
		pipeline_info.color_formats = { ctx.SwapchainFormat() };
		pipeline_info.push_constant_size = sizeof(ShaderConstants);
		pipeline = GraphicsPipeline(ctx, pipeline_info);
	}

	void SpriteBatch::End(FrameManager& frame_manager)
	{
		CommandBuffer& cmd_buf = frame_manager.GetCurrentCommandBuffer();

		/* The depth buffer must always be at least as big as the render area passed to
		   BeginRendering below, which tracks the frame size - otherwise a resize leaves
		   it too small, and rendering past its bounds is illegal (seen as a device-lost). */
		if (ds_buffer.Width() != frame_manager.FrameWidth() || ds_buffer.Height() != frame_manager.FrameHeight())
		{
			ds_buffer = DepthStencilBuffer(*ctx, frame_manager.FrameWidth(), frame_manager.FrameHeight(), DepthStencilFormat::D32);
		}

		if (sprite_list.size() > 0)
		{
			/* The GPU can still be drawing the previous frame, which uses the same buffers */
			cmd_buf.Barrier(sprite_buffer, ResourceUsage::ShaderRead, ResourceUsage::TransferDst);
			cmd_buf.Barrier(ds_buffer, ResourceUsage::DepthAttachment, ResourceUsage::DepthAttachment);

			cmd_buf.ScheduleUpload(sprite_list.data(), sprite_list.size() * sizeof(SpriteInternal), sprite_buffer);
			cmd_buf.Barrier(sprite_buffer, ResourceUsage::TransferDst, ResourceUsage::ShaderRead);

			/* Keep the shader's screen-size conversion in sync with the actual frame size,
			   otherwise sprites visually scale with the window instead of staying put. */
			const ShaderConstants constants{
				.screen_width = static_cast<float>(frame_manager.FrameWidth()),
				.screen_height = static_cast<float>(frame_manager.FrameHeight()),
				.sprite_buffer = sprite_buffer.Index(),
			};

			cmd_buf.BeginRendering({
				.color_targets = { { .view = frame_manager.GetCurrentTetureView(), .clear_color = Color{} } },
				.depth_target = { .view = ds_buffer.DefaultView(), .clear_depth = 0.0f },
				.width = frame_manager.FrameWidth(),
				.height = frame_manager.FrameHeight(),
			});

			cmd_buf.BindPipeline(pipeline);
			cmd_buf.PushConstants(&constants, sizeof(constants));
			cmd_buf.Draw(6, static_cast<u32>(sprite_list.size()));

			cmd_buf.EndRendering();
		}
	}
}