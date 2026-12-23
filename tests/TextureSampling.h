#pragma once
#include <lutra-gfx/Buffer.h>
#include <lutra-gfx/CommandBuffer.h>
#include <lutra-gfx/ComputePipeline.h>
#include <lutra-gfx/GraphicsContext.h>
#include <array>
#include <string>

namespace lgx
{
	/* The indices are those of the constants in Bindless.hlsli */
	constexpr u32 linear_clamp = 0;
	constexpr u32 linear_wrap = 1;
	constexpr u32 point_clamp = 2;

	inline ComputePipeline CreateComputePipeline(GraphicsContext& ctx, const std::string& shader, u32 push_constant_size)
	{
		const std::string path = std::string(TESTS_SHADER_DIR) + "/" + shader + ".cs.spv";
		ComputePipelineInfo pipeline_info{};
		pipeline_info.cs_name = path.c_str();
		pipeline_info.push_constant_size = push_constant_size;
		return ComputePipeline(ctx, pipeline_info);
	}

	/* Takes anything that is in lgx::textures_2d, which is a Texture, RenderTarget or DepthStencilBuffer */
	template <typename Sampled>
	std::array<float, 4> SampleInTheMiddle(GraphicsContext& ctx, Sampled& texture, ResourceUsage prev_usage, u32 sampler_index, float mip)
	{
		Buffer results(ctx, sizeof(std::array<float, 4>), BufferType::StorageBuffer);
		const struct
		{
			u32 texture_index;
			u32 sampler_index;
			u32 results;
			float u;
			float v;
			float mip;
		} constants{ texture.Index(), sampler_index, results.Index(), 0.5f, 0.5f, mip };
		ComputePipeline pipeline = CreateComputePipeline(ctx, "TextureSample", sizeof(constants));

		CommandBuffer cmd_buf(ctx);
		cmd_buf.Barrier(texture, prev_usage, ResourceUsage::ShaderRead);
		cmd_buf.BindPipeline(pipeline);
		cmd_buf.PushConstants(&constants, sizeof(constants));
		cmd_buf.Dispatch(1, 1, 1);
		cmd_buf.Barrier(results, ResourceUsage::ComputeWrite, ResourceUsage::TransferSrc);
		SubmitAndWait(ctx, cmd_buf);

		std::array<float, 4> color{};
		Download(ctx, results, color.data(), sizeof(color));
		return color;
	}
}
