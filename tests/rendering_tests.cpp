#include <gtest/gtest.h>
#include <lutra-gfx/CommandBuffer.h>
#include <lutra-gfx/DepthStencilBuffer.h>
#include <lutra-gfx/GraphicsContext.h>
#include <lutra-gfx/GraphicsPipeline.h>
#include <lutra-gfx/RenderTarget.h>
#include "TextureSampling.h"
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace lgx;

namespace
{
	constexpr float tolerance = 0.005f;

	GraphicsPipeline CreateGraphicsPipeline(GraphicsContext& ctx, const std::string& shader, GraphicsPipelineInfo pipeline_info)
	{
		const std::string path = std::string(TESTS_SHADER_DIR) + "/" + shader;
		const std::string vs_path = path + ".vs.spv";
		const std::string ps_path = path + ".ps.spv";
		pipeline_info.vs_name = vs_path.c_str();
		pipeline_info.ps_name = ps_path.c_str();
		return GraphicsPipeline(ctx, pipeline_info);
	}

	std::array<float, 4> ReadColor(GraphicsContext& ctx, RenderTarget& render_target)
	{
		return SampleInTheMiddle(ctx, render_target, ResourceUsage::ColorAttachment, point_clamp, 0.0f);
	}

	float ReadDepth(GraphicsContext& ctx, DepthStencilBuffer& depth_buffer)
	{
		return SampleInTheMiddle(ctx, depth_buffer, ResourceUsage::DepthAttachment, point_clamp, 0.0f)[0];
	}

	void ExpectColor(const std::array<float, 4>& color, const std::array<float, 4>& expected)
	{
		for (size_t i = 0; i < color.size(); i++)
		{
			EXPECT_NEAR(color[i], expected[i], tolerance) << "channel " << i;
		}
	}
}

TEST(Rendering, ToSeveralTargets_WritesEachWithItsOwnFormat)
{
	GraphicsContext ctx("Test context");
	RenderTarget color_target(ctx, 4, 4);
	RenderTarget normal_target(ctx, 4, 4, TextureFormat::RGBA16Float);
	GraphicsPipeline pipeline = CreateGraphicsPipeline(ctx, "FillTargets", { .color_formats = { TextureFormat::RGBA8, TextureFormat::RGBA16Float } });

	CommandBuffer cmd_buf(ctx);
	cmd_buf.BeginRendering({
		.color_targets = {
			{ .view = color_target.DefaultView(), .clear_color = Color{} },
			{ .view = normal_target.DefaultView(), .clear_color = Color{} },
		},
		.width = 4,
		.height = 4,
	});
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.Draw(3, 1);
	cmd_buf.EndRendering();
	SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(normal_target.Format(), TextureFormat::RGBA16Float);
	ExpectColor(ReadColor(ctx, color_target), { 1.0f, 0.0f, 0.2f, 0.4f });
	ExpectColor(ReadColor(ctx, normal_target), { -2.0f, 0.5f, 100.0f, 1.0f });
}

TEST(Rendering, ClearColors_AreSetPerTarget_AndKeepTheOthers)
{
	GraphicsContext ctx("Test context");
	RenderTarget kept_target(ctx, 4, 4);
	RenderTarget cleared_target(ctx, 4, 4);

	CommandBuffer cmd_buf(ctx);
	cmd_buf.BeginRendering({
		.color_targets = {
			{ .view = kept_target.DefaultView(), .clear_color = Color{ 1.0f, 0.0f, 0.0f, 1.0f } },
			{ .view = cleared_target.DefaultView(), .clear_color = Color{ 0.0f, 1.0f, 0.0f, 0.0f } },
		},
		.width = 4,
		.height = 4,
	});
	cmd_buf.EndRendering();
	cmd_buf.Barrier(kept_target, ResourceUsage::ColorAttachment, ResourceUsage::ColorAttachment);
	cmd_buf.Barrier(cleared_target, ResourceUsage::ColorAttachment, ResourceUsage::ColorAttachment);
	cmd_buf.BeginRendering({
		.color_targets = {
			{ .view = kept_target.DefaultView() },
			{ .view = cleared_target.DefaultView(), .clear_color = Color{ 0.0f, 0.0f, 1.0f, 1.0f } },
		},
		.width = 4,
		.height = 4,
	});
	cmd_buf.EndRendering();
	SubmitAndWait(ctx, cmd_buf);

	ExpectColor(ReadColor(ctx, kept_target), { 1.0f, 0.0f, 0.0f, 1.0f });
	ExpectColor(ReadColor(ctx, cleared_target), { 0.0f, 0.0f, 1.0f, 1.0f });
}

TEST(Rendering, ToAnSrgbTarget_StoresLinearColorsAsSrgb)
{
	GraphicsContext ctx("Test context");
	RenderTarget render_target(ctx, 1, 1, TextureFormat::RGBA8Srgb);

	CommandBuffer cmd_buf(ctx);
	cmd_buf.BeginRendering({
		.color_targets = { { .view = render_target.DefaultView(), .clear_color = Color{ 0.5f, 0.0f, 1.0f, 0.5f } } },
		.width = 1,
		.height = 1,
	});
	cmd_buf.EndRendering();
	cmd_buf.Barrier(render_target, ResourceUsage::ColorAttachment, ResourceUsage::TransferSrc);
	SubmitAndWait(ctx, cmd_buf);

	std::array<uint8_t, 4> pixel{};
	Download(ctx, render_target, pixel.data());
	constexpr int rounding = 1;
	EXPECT_NEAR(pixel[0], 188, rounding);
	EXPECT_EQ(pixel[1], 0);
	EXPECT_EQ(pixel[2], 255);
	EXPECT_NEAR(pixel[3], 128, rounding);
}

TEST(RenderingDeathTest, StorageIndex_OfAFormatThatCanNotBeWritten_ReportsTheFormat)
{
	GraphicsContext ctx("Test context");
	const RenderTarget render_target(ctx, 1, 1, TextureFormat::RGBA8Srgb);

	EXPECT_DEATH(render_target.StorageIndex(), "compute shaders that write to render targets with the format R8G8B8A8Srgb");
}

TEST(Rendering, Depth_CanBeReadByShadersAfterwards)
{
	GraphicsContext ctx("Test context");
	RenderTarget color_target(ctx, 4, 4);
	RenderTarget normal_target(ctx, 4, 4, TextureFormat::RGBA16Float);
	DepthStencilBuffer depth_buffer(ctx, 4, 4, DepthStencilFormat::D32);
	GraphicsPipeline pipeline = CreateGraphicsPipeline(ctx, "FillTargets", {
		.ds_info = { .depth_enabled = true },
		.color_formats = { TextureFormat::RGBA8, TextureFormat::RGBA16Float },
	});

	CommandBuffer cmd_buf(ctx);
	cmd_buf.BeginRendering({
		.color_targets = {
			{ .view = color_target.DefaultView(), .clear_color = Color{} },
			{ .view = normal_target.DefaultView(), .clear_color = Color{} },
		},
		.depth_target = { .view = depth_buffer.DefaultView(), .clear_depth = 0.0f },
		.width = 4,
		.height = 4,
	});
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.Draw(3, 1);
	cmd_buf.EndRendering();
	SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(ReadDepth(ctx, depth_buffer), 0.5f);
}

TEST(Rendering, WithoutColorTargets_ClearsTheDepth)
{
	GraphicsContext ctx("Test context");
	DepthStencilBuffer depth_buffer(ctx, 4, 4, DepthStencilFormat::D32);

	CommandBuffer cmd_buf(ctx);
	cmd_buf.BeginRendering({
		.depth_target = { .view = depth_buffer.DefaultView(), .clear_depth = 0.25f },
		.width = 4,
		.height = 4,
	});
	cmd_buf.EndRendering();
	SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(ReadDepth(ctx, depth_buffer), 0.25f);
}
