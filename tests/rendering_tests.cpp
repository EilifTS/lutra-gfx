#include <gtest/gtest.h>
#include <lutra-gfx/Buffer.h>
#include <lutra-gfx/CommandBuffer.h>
#include <lutra-gfx/DepthStencilBuffer.h>
#include <lutra-gfx/GraphicsContext.h>
#include <lutra-gfx/GraphicsPipeline.h>
#include <lutra-gfx/RenderTarget.h>
#include "TextureSampling.h"
#include <array>
#include <cstdint>
#include <functional>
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

TEST(Rendering, ReadOnlyDepth_IsTestedAndReadByShadersAtTheSameTime)
{
	struct Constants
	{
		float depth{};
		u32 depth_texture{};
	};
	GraphicsContext ctx("Test context");
	RenderTarget render_target(ctx, 4, 4, TextureFormat::RGBA16Float);
	DepthStencilBuffer depth_buffer(ctx, 4, 4, DepthStencilFormat::D32);
	GraphicsPipeline pipeline = CreateGraphicsPipeline(ctx, "DepthToColor", {
		.ds_info = { .depth_enabled = true, .depth_write_enabled = false },
		.blend_mode = BlendMode::PremultipliedAlpha,
		.color_formats = { TextureFormat::RGBA16Float },
		.push_constant_size = sizeof(Constants),
	});

	CommandBuffer cmd_buf(ctx);
	cmd_buf.BeginRendering({
		.depth_target = { .view = depth_buffer.DefaultView(), .clear_depth = 0.25f },
		.width = 4,
		.height = 4,
	});
	cmd_buf.EndRendering();
	cmd_buf.Barrier(depth_buffer, ResourceUsage::DepthAttachment, ResourceUsage::DepthRead);
	cmd_buf.BeginRendering({
		.color_targets = { { .view = render_target.DefaultView(), .clear_color = Color{} } },
		.depth_target = { .view = depth_buffer.DefaultView(), .is_read_only = true },
		.width = 4,
		.height = 4,
	});
	cmd_buf.BindPipeline(pipeline);
	for (const float depth : { 0.5f, 0.125f })
	{
		const Constants constants{ .depth = depth, .depth_texture = depth_buffer.Index() };
		cmd_buf.PushConstants(&constants, sizeof(constants));
		cmd_buf.Draw(3, 1);
	}
	cmd_buf.EndRendering();
	cmd_buf.Barrier(depth_buffer, ResourceUsage::DepthRead, ResourceUsage::DepthAttachment);
	SubmitAndWait(ctx, cmd_buf);

	/* Only the nearest of the two is drawn, and adds the depth once */
	ExpectColor(ReadColor(ctx, render_target), { 0.25f, 0.0f, 0.0f, 1.0f });
	EXPECT_EQ(ReadDepth(ctx, depth_buffer), 0.25f);
}

namespace
{
	/* Covers the whole target, with vertices that go clockwise on the screen by default */
	struct Triangle
	{
		Color color{};
		float depth{};
		u32 is_counterclockwise{};
	};

	struct RenderedPixel
	{
		std::array<float, 4> color{};
		float depth{};
	};

	/* Draws each triangle with its pipeline, all in the same rendering, on an opaque green that is the furthest away */
	RenderedPixel DrawTriangles(GraphicsContext& ctx, const std::vector<std::pair<GraphicsPipelineInfo, Triangle>>& draws)
	{
		RenderTarget render_target(ctx, 4, 4, TextureFormat::RGBA16Float);
		DepthStencilBuffer depth_buffer(ctx, 4, 4, DepthStencilFormat::D32);

		std::vector<GraphicsPipeline> pipelines{};
		for (auto [pipeline_info, triangle] : draws)
		{
			pipeline_info.ds_info.depth_enabled = true;
			pipeline_info.color_formats = { TextureFormat::RGBA16Float };
			pipeline_info.push_constant_size = sizeof(Triangle);
			pipelines.push_back(CreateGraphicsPipeline(ctx, "ColoredTriangle", pipeline_info));
		}

		CommandBuffer cmd_buf(ctx);
		cmd_buf.BeginRendering({
			.color_targets = { { .view = render_target.DefaultView(), .clear_color = Color{ 0.0f, 1.0f, 0.0f, 1.0f } } },
			.depth_target = { .view = depth_buffer.DefaultView(), .clear_depth = 0.0f },
			.width = 4,
			.height = 4,
		});
		for (size_t i = 0; i < draws.size(); i++)
		{
			cmd_buf.BindPipeline(pipelines[i]);
			cmd_buf.PushConstants(&draws[i].second, sizeof(Triangle));
			cmd_buf.Draw(3, 1);
		}
		cmd_buf.EndRendering();
		SubmitAndWait(ctx, cmd_buf);

		return { ReadColor(ctx, render_target), ReadDepth(ctx, depth_buffer) };
	}

	constexpr Color red{ 1.0f, 0.0f, 0.0f, 1.0f };
	constexpr std::array<float, 4> green_pixel = { 0.0f, 1.0f, 0.0f, 1.0f };
	constexpr std::array<float, 4> red_pixel = { 1.0f, 0.0f, 0.0f, 1.0f };
	constexpr std::array<float, 4> blue_pixel = { 0.0f, 0.0f, 1.0f, 1.0f };
}

TEST(Pipeline, BlendModeNone_ReplacesTheTarget)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, { { {}, { .color = { 0.8f, 0.0f, 0.4f, 0.25f } } } });

	ExpectColor(pixel.color, { 0.8f, 0.0f, 0.4f, 0.25f });
}

TEST(Pipeline, BlendModeAlpha_CoversTheTargetByTheAlpha)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, { { { .blend_mode = BlendMode::Alpha }, { .color = { 0.8f, 0.0f, 0.4f, 0.25f } } } });

	ExpectColor(pixel.color, { 0.2f, 0.75f, 0.1f, 1.0f });
}

TEST(Pipeline, BlendModePremultipliedAlpha_AddsTheColorAsItIs)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, { { { .blend_mode = BlendMode::PremultipliedAlpha }, { .color = { 0.8f, 0.0f, 0.4f, 0.25f } } } });

	ExpectColor(pixel.color, { 0.8f, 0.75f, 0.4f, 1.0f });
}

TEST(Pipeline, CullBackFaces_KeepsClockwiseTriangles)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, { { { .cull_back_faces = true }, { .color = red } } });

	ExpectColor(pixel.color, red_pixel);
}

TEST(Pipeline, CullBackFaces_SkipsCounterclockwiseTriangles)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, { { { .cull_back_faces = true }, { .color = red, .is_counterclockwise = true } } });

	ExpectColor(pixel.color, green_pixel);
}

TEST(Pipeline, WithoutCulling_KeepsCounterclockwiseTriangles)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, { { {}, { .color = red, .is_counterclockwise = true } } });

	ExpectColor(pixel.color, red_pixel);
}

TEST(Pipeline, DepthWriteEnabled_HidesWhatIsDrawnBehindIt)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, {
		{ {}, { .color = red, .depth = 0.75f } },
		{ {}, { .color = { 0.0f, 0.0f, 1.0f, 1.0f }, .depth = 0.5f } },
	});

	ExpectColor(pixel.color, red_pixel);
	EXPECT_EQ(pixel.depth, 0.75f);
}

TEST(Pipeline, DepthWriteDisabled_DoesNotHideWhatIsDrawnBehindIt)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, {
		{ { .ds_info = { .depth_write_enabled = false } }, { .color = red, .depth = 0.75f } },
		{ {}, { .color = { 0.0f, 0.0f, 1.0f, 1.0f }, .depth = 0.5f } },
	});

	ExpectColor(pixel.color, blue_pixel);
	EXPECT_EQ(pixel.depth, 0.5f);
}

TEST(Pipeline, DepthWriteDisabled_IsStillHiddenByWhatIsInFront)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, {
		{ {}, { .color = red, .depth = 0.75f } },
		{ { .ds_info = { .depth_write_enabled = false } }, { .color = { 0.0f, 0.0f, 1.0f, 1.0f }, .depth = 0.5f } },
	});

	ExpectColor(pixel.color, red_pixel);
}

TEST(Pipeline, DepthTestFurtherOrEqual_DrawsWhatIsBehind)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, {
		{ {}, { .color = red, .depth = 0.75f } },
		{ { .ds_info = { .depth_test = DepthTest::FurtherOrEqual } }, { .color = { 0.0f, 0.0f, 1.0f, 1.0f }, .depth = 0.5f } },
	});

	ExpectColor(pixel.color, blue_pixel);
	EXPECT_EQ(pixel.depth, 0.5f);
}

TEST(Pipeline, DepthTestFurtherOrEqual_SkipsWhatIsInFront)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, {
		{ {}, { .color = red, .depth = 0.5f } },
		{ { .ds_info = { .depth_test = DepthTest::FurtherOrEqual } }, { .color = { 0.0f, 0.0f, 1.0f, 1.0f }, .depth = 0.75f } },
	});

	ExpectColor(pixel.color, red_pixel);
	EXPECT_EQ(pixel.depth, 0.5f);
}

TEST(Pipeline, WithoutDepthClamp_SkipsWhatIsNearerThanTheNearestDepth)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, { { {}, { .color = red, .depth = 1.5f } } });

	ExpectColor(pixel.color, green_pixel);
}

TEST(Pipeline, DepthClampEnabled_DrawsWhatIsTooNearAtTheNearestDepth)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, { { { .ds_info = { .depth_clamp_enabled = true } }, { .color = red, .depth = 1.5f } } });

	ExpectColor(pixel.color, red_pixel);
	EXPECT_EQ(pixel.depth, 1.0f);
}

TEST(Pipeline, DepthClampEnabled_DrawsWhatIsTooFarAwayAtTheFurthestDepth)
{
	GraphicsContext ctx("Test context");

	const RenderedPixel pixel = DrawTriangles(ctx, { { { .ds_info = { .depth_clamp_enabled = true } }, { .color = red, .depth = -0.5f } } });

	ExpectColor(pixel.color, red_pixel);
	EXPECT_EQ(pixel.depth, 0.0f);
}

namespace
{
	constexpr u32 column_count = 4;
	constexpr u32 indices_per_column = 6;

	/* The vertices are pairs of the top and the bottom of each edge between the columns */
	template <typename Index>
	std::vector<Index> CreateColumnIndices(const std::vector<u32>& columns)
	{
		std::vector<Index> indices{};
		for (const u32 column : columns)
		{
			const u32 top_left = column * 2;
			for (const u32 corner : { 0, 2, 1, 1, 2, 3 })
			{
				indices.push_back(static_cast<Index>(top_left + corner));
			}
		}
		return indices;
	}

	struct IndexedDraw
	{
		IndexFormat format{ IndexFormat::U32 };
		u32 index_count{};
		u32 instance_count{ 1 };
		u32 first_index{};
	};

	/* Calls record_draws for a target with one pixel per column, and returns which of them were covered */
	template <typename Index>
	std::array<bool, column_count> RenderColumns(GraphicsContext& ctx, const std::vector<Index>& indices, IndexFormat format, const std::function<void(CommandBuffer&)>& record_draws)
	{
		std::vector<std::array<float, 2>> vertices{};
		for (u32 edge = 0; edge <= column_count; edge++)
		{
			const float x = -1.0f + 2.0f * static_cast<float>(edge) / column_count;
			vertices.push_back({ x, -1.0f });
			vertices.push_back({ x, 1.0f });
		}
		const u64 vertices_size = vertices.size() * sizeof(vertices[0]);
		const u64 indices_size = indices.size() * sizeof(Index);
		Buffer vertex_buffer(ctx, vertices_size, BufferType::StorageBuffer);
		Buffer index_buffer(ctx, indices_size, BufferType::StorageBuffer);
		RenderTarget render_target(ctx, column_count, 1);
		const u32 vertex_buffer_index = vertex_buffer.Index();
		GraphicsPipeline pipeline = CreateGraphicsPipeline(ctx, "IndexedColumns", { .push_constant_size = sizeof(vertex_buffer_index) });

		CommandBuffer cmd_buf(ctx);
		cmd_buf.ScheduleUpload(vertices.data(), vertices_size, vertex_buffer);
		cmd_buf.ScheduleUpload(indices.data(), indices_size, index_buffer);
		cmd_buf.Barrier(vertex_buffer, ResourceUsage::TransferDst, ResourceUsage::ShaderRead);
		cmd_buf.Barrier(index_buffer, ResourceUsage::TransferDst, ResourceUsage::IndexRead);
		cmd_buf.BeginRendering({
			.color_targets = { { .view = render_target.DefaultView(), .clear_color = Color{} } },
			.width = column_count,
			.height = 1,
		});
		cmd_buf.BindPipeline(pipeline);
		cmd_buf.PushConstants(&vertex_buffer_index, sizeof(vertex_buffer_index));
		cmd_buf.BindIndexBuffer(index_buffer, format);
		record_draws(cmd_buf);
		cmd_buf.EndRendering();
		cmd_buf.Barrier(render_target, ResourceUsage::ColorAttachment, ResourceUsage::TransferSrc);
		SubmitAndWait(ctx, cmd_buf);

		std::array<std::array<uint8_t, 4>, column_count> pixels{};
		Download(ctx, render_target, pixels.data());
		std::array<bool, column_count> covered{};
		for (u32 column = 0; column < column_count; column++)
		{
			covered[column] = pixels[column][0] == 255;
		}
		return covered;
	}

	template <typename Index>
	std::array<bool, column_count> DrawColumns(GraphicsContext& ctx, const std::vector<Index>& indices, const IndexedDraw& draw)
	{
		return RenderColumns(ctx, indices, draw.format, [&draw](CommandBuffer& cmd_buf)
			{
				cmd_buf.DrawIndexed(draw.index_count, draw.instance_count, draw.first_index);
			});
	}

	/* Uploads the draws first, and then does draw_count of them */
	std::array<bool, column_count> DrawColumnsIndirect(GraphicsContext& ctx, const std::vector<u32>& indices, const std::vector<DrawIndexedArguments>& draws, u32 draw_count, u64 offset = 0)
	{
		const u64 draws_size = draws.size() * sizeof(DrawIndexedArguments);
		Buffer arguments(ctx, draws_size, BufferType::StorageBuffer);
		CommandBuffer upload_cmd_buf(ctx);
		upload_cmd_buf.ScheduleUpload(draws.data(), draws_size, arguments);
		upload_cmd_buf.Barrier(arguments, ResourceUsage::TransferDst, ResourceUsage::IndirectRead);
		SubmitAndWait(ctx, upload_cmd_buf);

		return RenderColumns(ctx, indices, IndexFormat::U32, [&](CommandBuffer& cmd_buf)
			{
				cmd_buf.DrawIndexedIndirect(arguments, draw_count, offset);
			});
	}
}

TEST(DrawIndexed, With32BitIndices_DrawsTheIndexedVertices)
{
	GraphicsContext ctx("Test context");
	const std::vector<uint32_t> indices = CreateColumnIndices<uint32_t>({ 0, 3 });

	const auto covered = DrawColumns(ctx, indices, { .format = IndexFormat::U32, .index_count = 2 * indices_per_column });

	EXPECT_EQ(covered, (std::array<bool, column_count>{ true, false, false, true }));
}

TEST(DrawIndexed, With16BitIndices_DrawsTheIndexedVertices)
{
	GraphicsContext ctx("Test context");
	const std::vector<uint16_t> indices = CreateColumnIndices<uint16_t>({ 0, 3 });

	const auto covered = DrawColumns(ctx, indices, { .format = IndexFormat::U16, .index_count = 2 * indices_per_column });

	EXPECT_EQ(covered, (std::array<bool, column_count>{ true, false, false, true }));
}

TEST(DrawIndexed, FromAFirstIndex_SkipsTheIndicesBeforeIt)
{
	GraphicsContext ctx("Test context");
	const std::vector<uint32_t> indices = CreateColumnIndices<uint32_t>({ 0, 2, 3 });

	const auto covered = DrawColumns(ctx, indices, { .index_count = indices_per_column, .first_index = indices_per_column });

	EXPECT_EQ(covered, (std::array<bool, column_count>{ false, false, true, false }));
}

TEST(DrawIndexed, SeveralInstances_DrawTheSameIndicesWithTheirOwnId)
{
	GraphicsContext ctx("Test context");
	const std::vector<uint32_t> indices = CreateColumnIndices<uint32_t>({ 1 });

	const auto covered = DrawColumns(ctx, indices, { .index_count = indices_per_column, .instance_count = 2 });

	EXPECT_EQ(covered, (std::array<bool, column_count>{ false, true, true, false }));
}

TEST(DrawIndexedIndirect, WithSeveralDraws_DoesEachWithItsOwnArguments)
{
	GraphicsContext ctx("Test context");
	const std::vector<u32> indices = CreateColumnIndices<u32>({ 0, 3 });

	const auto covered = DrawColumnsIndirect(ctx, indices, {
		{ .index_count = indices_per_column, .instance_count = 1 },
		{ .index_count = indices_per_column, .instance_count = 1, .first_index = indices_per_column },
	}, 2);

	EXPECT_EQ(covered, (std::array<bool, column_count>{ true, false, false, true }));
}

TEST(DrawIndexedIndirect, WithoutInstances_DrawsNothing)
{
	GraphicsContext ctx("Test context");
	const std::vector<u32> indices = CreateColumnIndices<u32>({ 0, 3 });

	const auto covered = DrawColumnsIndirect(ctx, indices, {
		{ .index_count = indices_per_column, .instance_count = 0 },
		{ .index_count = indices_per_column, .instance_count = 1, .first_index = indices_per_column },
	}, 2);

	EXPECT_EQ(covered, (std::array<bool, column_count>{ false, false, false, true }));
}

TEST(DrawIndexedIndirect, WithAVertexOffset_AddsItToTheIndices)
{
	GraphicsContext ctx("Test context");
	constexpr int32_t vertices_per_edge = 2;

	const auto covered = DrawColumnsIndirect(ctx, CreateColumnIndices<u32>({ 0 }), {
		{ .index_count = indices_per_column, .instance_count = 1, .vertex_offset = 2 * vertices_per_edge },
	}, 1);

	EXPECT_EQ(covered, (std::array<bool, column_count>{ false, false, true, false }));
}

TEST(DrawIndexedIndirect, WithAFirstInstance_StartsTheInstanceIdThere)
{
	GraphicsContext ctx("Test context");

	const auto covered = DrawColumnsIndirect(ctx, CreateColumnIndices<u32>({ 0 }), {
		{ .index_count = indices_per_column, .instance_count = 2, .first_instance = 2 },
	}, 1);

	EXPECT_EQ(covered, (std::array<bool, column_count>{ false, false, true, true }));
}

TEST(DrawIndexedIndirect, FromAnOffset_SkipsTheDrawsBeforeIt)
{
	GraphicsContext ctx("Test context");

	const auto covered = DrawColumnsIndirect(ctx, CreateColumnIndices<u32>({ 0 }), {
		{ .index_count = indices_per_column, .instance_count = 1 },
		{ .index_count = indices_per_column, .instance_count = 1, .first_instance = 1 },
		{ .index_count = indices_per_column, .instance_count = 1, .first_instance = 2 },
	}, 1, sizeof(DrawIndexedArguments));

	EXPECT_EQ(covered, (std::array<bool, column_count>{ false, true, false, false }));
}
