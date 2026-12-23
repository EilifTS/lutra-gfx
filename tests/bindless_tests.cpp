#include <gtest/gtest.h>
#include <lutra-gfx/Buffer.h>
#include <lutra-gfx/CommandBuffer.h>
#include <lutra-gfx/ComputePipeline.h>
#include <lutra-gfx/GraphicsContext.h>
#include <lutra-gfx/GraphicsPipeline.h>
#include <lutra-gfx/Image.h>
#include <lutra-gfx/RenderTarget.h>
#include <lutra-gfx/Texture.h>
#include <lutra-gfx/Texture3D.h>
#include "internal/GraphicsContextInternal.h"
#include <array>
#include <cstdint>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace lgx;

namespace
{
	Buffer CreateStorageBuffer(GraphicsContext& ctx, const std::vector<u32>& values)
	{
		const u64 size = values.size() * sizeof(u32);
		Buffer buffer(ctx, size, BufferType::StorageBuffer);

		CommandBuffer cmd_buf(ctx);
		cmd_buf.ScheduleUpload(values.data(), size, buffer);
		SubmitAndWait(ctx, cmd_buf);
		return buffer;
	}

	std::vector<u32> ReadBuffer(GraphicsContext& ctx, Buffer& buffer)
	{
		std::vector<u32> values(buffer.Size() / sizeof(u32));
		Download(ctx, buffer, values.data(), buffer.Size());
		return values;
	}

	Texture CreateSinglePixelTexture(GraphicsContext& ctx, uint8_t red)
	{
		Image image(1, 1);
		image.SetData(0, red);
		image.SetData(1, 0);
		image.SetData(2, 0);
		image.SetData(3, 255);
		return Texture(ctx, image);
	}

	ComputePipeline CreateBindlessComputePipeline(GraphicsContext& ctx, const std::string& shader, u32 push_constant_size)
	{
		const std::string path = std::string(TESTS_SHADER_DIR) + "/" + shader + ".cs.spv";
		ComputePipelineInfo pipeline_info{};
		pipeline_info.cs_name = path.c_str();
		pipeline_info.push_constant_size = push_constant_size;
		return ComputePipeline(ctx, pipeline_info);
	}

	struct CopyConstants
	{
		u32 source{};
		u32 destination{};
	};

	/* Draws one pixel per texture, all in the same draw, and returns the red of each */
	std::vector<uint8_t> DrawEveryTexture(GraphicsContext& ctx, const std::vector<Texture>& textures)
	{
		std::vector<u32> texture_indices{};
		for (const Texture& texture : textures)
		{
			texture_indices.push_back(texture.Index());
		}
		Buffer index_buffer = CreateStorageBuffer(ctx, texture_indices);
		const u32 index_buffer_index = index_buffer.Index();

		const std::string vs_path = std::string(TESTS_SHADER_DIR) + "/BindlessDraw.vs.spv";
		const std::string ps_path = std::string(TESTS_SHADER_DIR) + "/BindlessDraw.ps.spv";
		GraphicsPipelineInfo pipeline_info{};
		pipeline_info.vs_name = vs_path.c_str();
		pipeline_info.ps_name = ps_path.c_str();
		pipeline_info.push_constant_size = sizeof(index_buffer_index);
		GraphicsPipeline pipeline(ctx, pipeline_info);

		const u32 width = static_cast<u32>(textures.size());
		RenderTarget render_target(ctx, width, 1);

		CommandBuffer cmd_buf(ctx);
		cmd_buf.BeginRendering({ .color_targets = { { .view = render_target.DefaultView(), .clear_color = Color{} } }, .width = width, .height = 1 });
		cmd_buf.BindPipeline(pipeline);
		cmd_buf.PushConstants(&index_buffer_index, sizeof(index_buffer_index));
		cmd_buf.Draw(3, 1);
		cmd_buf.EndRendering();
		cmd_buf.Barrier(render_target, ResourceUsage::ColorAttachment, ResourceUsage::TransferSrc);
		SubmitAndWait(ctx, cmd_buf);

		std::vector<uint8_t> pixels(textures.size() * 4);
		Download(ctx, render_target, pixels.data());

		std::vector<uint8_t> reds{};
		for (size_t i = 0; i < pixels.size(); i += 4)
		{
			reds.push_back(pixels[i]);
		}
		return reds;
	}

	struct SampleResults
	{
		float texture_2d{};
		float texture_3d{};
	};

	/* Samples textures that are 0 in the left half and 1 in the right half */
	SampleResults SampleTwoTexels(GraphicsContext& ctx, u32 sampler_index, float u)
	{
		Image image(2, 1);
		for (u32 i = 0; i < 8; i++)
		{
			image.SetData(i, i < 4 ? 0 : 255);
		}
		Texture texture_2d(ctx, image);

		Texture3D texture_3d(ctx, { .width = 2, .height = 1, .depth = 1, .format = TextureFormat::R32Float });
		const std::array<float, 2> texels = { 0.0f, 1.0f };
		Buffer results(ctx, sizeof(SampleResults), BufferType::StorageBuffer);

		const struct
		{
			u32 texture_2d;
			u32 texture_3d;
			u32 sampler_index;
			u32 results;
			float u;
		} constants{ texture_2d.Index(), texture_3d.Index(), sampler_index, results.Index(), u };
		ComputePipeline pipeline = CreateBindlessComputePipeline(ctx, "BindlessSample", sizeof(constants));

		CommandBuffer cmd_buf(ctx);
		cmd_buf.ScheduleUpload(texels.data(), texture_3d, 0);
		cmd_buf.Barrier(texture_3d, ResourceUsage::TransferDst, ResourceUsage::ShaderRead);
		cmd_buf.BindPipeline(pipeline);
		cmd_buf.PushConstants(&constants, sizeof(constants));
		cmd_buf.Dispatch(1, 1, 1);
		cmd_buf.Barrier(results, ResourceUsage::ComputeWrite, ResourceUsage::TransferSrc);
		SubmitAndWait(ctx, cmd_buf);

		SampleResults sampled{};
		Download(ctx, results, &sampled, sizeof(sampled));
		return sampled;
	}
}

TEST(Bindless, Dispatches_WithDifferentIndices_UseDifferentBuffers)
{
	GraphicsContext ctx("Test context");
	const std::vector<u32> first_values = { 1, 2, 3, 4 };
	const std::vector<u32> second_values = { 5, 6, 7, 8 };
	Buffer first_source = CreateStorageBuffer(ctx, first_values);
	Buffer second_source = CreateStorageBuffer(ctx, second_values);
	Buffer first_destination = CreateStorageBuffer(ctx, { 0, 0, 0, 0 });
	Buffer second_destination = CreateStorageBuffer(ctx, { 0, 0, 0, 0 });
	ComputePipeline pipeline = CreateBindlessComputePipeline(ctx, "BindlessCopy", sizeof(CopyConstants));

	CommandBuffer cmd_buf(ctx);
	cmd_buf.BindPipeline(pipeline);
	const CopyConstants first_copy{ first_source.Index(), first_destination.Index() };
	cmd_buf.PushConstants(&first_copy, sizeof(first_copy));
	cmd_buf.Dispatch(4, 1, 1);
	const CopyConstants second_copy{ second_source.Index(), second_destination.Index() };
	cmd_buf.PushConstants(&second_copy, sizeof(second_copy));
	cmd_buf.Dispatch(4, 1, 1);
	cmd_buf.Barrier(first_destination, ResourceUsage::ComputeWrite, ResourceUsage::TransferSrc);
	cmd_buf.Barrier(second_destination, ResourceUsage::ComputeWrite, ResourceUsage::TransferSrc);
	SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(ReadBuffer(ctx, first_destination), first_values);
	EXPECT_EQ(ReadBuffer(ctx, second_destination), second_values);
}

TEST(Bindless, DifferentPipelines_InTheSameCommandBuffer_UseTheirOwnIndices)
{
	GraphicsContext ctx("Test context");
	Buffer values = CreateStorageBuffer(ctx, { 1, 2, 3, 4 });
	Buffer copied_values = CreateStorageBuffer(ctx, { 0, 0, 0, 0 });
	ComputePipeline copy_pipeline = CreateBindlessComputePipeline(ctx, "BindlessCopy", sizeof(CopyConstants));
	ComputePipeline double_pipeline = CreateBindlessComputePipeline(ctx, "DoubleBuffer", sizeof(u32));
	const u32 values_index = values.Index();
	const u32 copied_values_index = copied_values.Index();

	CommandBuffer cmd_buf(ctx);
	cmd_buf.BindPipeline(double_pipeline);
	cmd_buf.PushConstants(&values_index, sizeof(values_index));
	cmd_buf.Dispatch(4, 1, 1);
	cmd_buf.Barrier(values, ResourceUsage::ComputeReadWrite, ResourceUsage::ShaderRead);

	const CopyConstants copy{ values.Index(), copied_values.Index() };
	cmd_buf.BindPipeline(copy_pipeline);
	cmd_buf.PushConstants(&copy, sizeof(copy));
	cmd_buf.Dispatch(4, 1, 1);
	cmd_buf.Barrier(copied_values, ResourceUsage::ComputeWrite, ResourceUsage::ComputeReadWrite);

	cmd_buf.BindPipeline(double_pipeline);
	cmd_buf.PushConstants(&copied_values_index, sizeof(copied_values_index));
	cmd_buf.Dispatch(4, 1, 1);
	cmd_buf.Barrier(copied_values, ResourceUsage::ComputeReadWrite, ResourceUsage::TransferSrc);
	SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(ReadBuffer(ctx, copied_values), (std::vector<u32>{ 4, 8, 12, 16 }));
}

TEST(Bindless, Draw_WithManyTextures_SamplesEachOfThem)
{
	GraphicsContext ctx("Test context");
	std::vector<Texture> textures{};
	std::vector<uint8_t> expected_reds{};
	for (u32 i = 0; i < 200; i++)
	{
		const uint8_t red = static_cast<uint8_t>(255 - i);
		textures.push_back(CreateSinglePixelTexture(ctx, red));
		expected_reds.push_back(red);
	}

	EXPECT_EQ(DrawEveryTexture(ctx, textures), expected_reds);
}

TEST(Bindless, Index_OfADestroyedTexture_IsReusedForTheNextOne)
{
	GraphicsContext ctx("Test context");
	std::vector<Texture> textures{};
	textures.push_back(CreateSinglePixelTexture(ctx, 10));
	textures.push_back(CreateSinglePixelTexture(ctx, 20));
	const u32 destroyed_index = textures[0].Index();

	textures[0] = Texture{};
	textures[0] = CreateSinglePixelTexture(ctx, 30);

	EXPECT_EQ(textures[0].Index(), destroyed_index);
	EXPECT_EQ(DrawEveryTexture(ctx, textures), (std::vector<uint8_t>{ 30, 20 }));
}

TEST(Bindless, Index_StaysTheSame_WhenABufferIsMoved)
{
	GraphicsContext ctx("Test context");
	Buffer buffer = CreateStorageBuffer(ctx, { 1 });
	const u32 index = buffer.Index();

	const Buffer moved_buffer = std::move(buffer);
	const Buffer other_buffer = CreateStorageBuffer(ctx, { 2 });

	EXPECT_EQ(moved_buffer.Index(), index);
	EXPECT_NE(other_buffer.Index(), index);
}

TEST(Bindless, StorageImages_AreWrittenByIndex)
{
	GraphicsContext ctx("Test context");
	RenderTarget image_2d(ctx, 1, 1);
	Texture3D image_3d(ctx, { .width = 2, .height = 2, .depth = 2, .format = TextureFormat::R32Float, .mip_count = 2, .storage = true });
	const std::array<u32, 2> constants = { image_2d.StorageIndex(), image_3d.StorageIndex(1) };
	ComputePipeline pipeline = CreateBindlessComputePipeline(ctx, "BindlessStorageImages", sizeof(constants));

	CommandBuffer cmd_buf(ctx);
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.PushConstants(constants.data(), sizeof(constants));
	cmd_buf.Dispatch(1, 1, 1);
	cmd_buf.Barrier(image_2d, ResourceUsage::ComputeWrite, ResourceUsage::TransferSrc);
	cmd_buf.Barrier(image_3d, ResourceUsage::ComputeWrite, ResourceUsage::TransferSrc);
	SubmitAndWait(ctx, cmd_buf);

	std::array<uint8_t, 4> pixel{};
	Download(ctx, image_2d, pixel.data());
	float second_mip = 0.0f;
	Download(ctx, image_3d, &second_mip, 1);
	EXPECT_EQ(pixel, (std::array<uint8_t, 4>{ 255, 0, 255, 0 }));
	EXPECT_EQ(second_mip, 7.0f);
}

TEST(Bindless, Mips_CanBeGeneratedFromTheOneBefore)
{
	GraphicsContext ctx("Test context");
	Texture3D texture(ctx, { .width = 4, .height = 4, .depth = 4, .format = TextureFormat::R32Float, .mip_count = 3, .storage = true });
	std::vector<float> texels(4 * 4 * 4);
	for (size_t i = 0; i < texels.size(); i++)
	{
		texels[i] = static_cast<float>(i);
	}
	ComputePipeline pipeline = CreateBindlessComputePipeline(ctx, "BindlessDownsample", 3 * sizeof(u32));

	CommandBuffer cmd_buf(ctx);
	cmd_buf.ScheduleUpload(texels.data(), texture, 0);
	cmd_buf.Barrier(texture, ResourceUsage::TransferDst, ResourceUsage::ShaderRead);
	cmd_buf.BindPipeline(pipeline);
	for (u32 mip = 1; mip < texture.MipCount(); mip++)
	{
		const std::array<u32, 3> constants = { texture.Index(), mip - 1, texture.StorageIndex(mip) };
		const u32 side = CalculateMipSize(texture.Width(), mip);
		cmd_buf.PushConstants(constants.data(), sizeof(constants));
		cmd_buf.Dispatch(side, side, side);
		cmd_buf.Barrier(texture, ResourceUsage::ComputeWrite, ResourceUsage::ShaderRead);
	}
	cmd_buf.Barrier(texture, ResourceUsage::ComputeWrite, ResourceUsage::TransferSrc);
	SubmitAndWait(ctx, cmd_buf);

	/* The average of eight texels is the first of them, plus half a step along x (1), y (4) and z (16) */
	std::vector<float> first_generated_mip(2 * 2 * 2);
	Download(ctx, texture, first_generated_mip.data(), 1);
	const std::vector<float> expected = { 10.5f, 12.5f, 18.5f, 20.5f, 42.5f, 44.5f, 50.5f, 52.5f };
	constexpr float tolerance = 0.01f;
	for (size_t i = 0; i < expected.size(); i++)
	{
		EXPECT_NEAR(first_generated_mip[i], expected[i], tolerance) << "texel " << i;
	}

	float last_mip = 0.0f;
	Download(ctx, texture, &last_mip, 2);
	EXPECT_NEAR(last_mip, 31.5f, tolerance);
}

/* The indices are those of the constants in Bindless.hlsli */
class BindlessSampler : public testing::TestWithParam<std::tuple<u32, float, float>>
{
};

TEST_P(BindlessSampler, FiltersAndWrapsLikeItsName)
{
	const auto [sampler_index, expected_between_texels, expected_past_the_edge] = GetParam();
	GraphicsContext ctx("Test context");

	const SampleResults between_texels = SampleTwoTexels(ctx, sampler_index, 0.375f);
	const SampleResults past_the_edge = SampleTwoTexels(ctx, sampler_index, 1.125f);

	constexpr float tolerance = 0.01f;
	EXPECT_NEAR(between_texels.texture_2d, expected_between_texels, tolerance);
	EXPECT_NEAR(between_texels.texture_3d, expected_between_texels, tolerance);
	EXPECT_NEAR(past_the_edge.texture_2d, expected_past_the_edge, tolerance);
	EXPECT_NEAR(past_the_edge.texture_3d, expected_past_the_edge, tolerance);
}

static std::string SamplerName(const testing::TestParamInfo<BindlessSampler::ParamType>& test)
{
	constexpr std::array<const char*, 4> names = { "LinearClamp", "LinearWrap", "PointClamp", "PointWrap" };
	return names[std::get<0>(test.param)];
}

INSTANTIATE_TEST_SUITE_P(Bindless, BindlessSampler, testing::Values(
	std::make_tuple(0u, 0.25f, 1.0f),
	std::make_tuple(1u, 0.25f, 0.25f),
	std::make_tuple(2u, 0.0f, 1.0f),
	std::make_tuple(3u, 0.0f, 0.0f)),
	SamplerName);

TEST(Bindless, StorageBuffer_LargerThanShadersCanSee_StillWorks)
{
	GraphicsContext ctx("Test context");
	const u64 visible_size = ctx.internal->limits.maxStorageBufferRange;
	constexpr u64 most_memory_to_use = 256 * 1024 * 1024;
	if (visible_size >= most_memory_to_use)
	{
		GTEST_SKIP() << "It would take too much memory on this GPU";
	}

	Buffer large_buffer(ctx, visible_size + sizeof(u32), BufferType::StorageBuffer);
	Buffer destination = CreateStorageBuffer(ctx, { 0 });
	const CopyConstants copy{ large_buffer.Index(), destination.Index() };
	ComputePipeline pipeline = CreateBindlessComputePipeline(ctx, "BindlessCopy", sizeof(copy));

	CommandBuffer cmd_buf(ctx);
	cmd_buf.FillBuffer(large_buffer, 5, 0, sizeof(u32));
	cmd_buf.Barrier(large_buffer, ResourceUsage::TransferDst, ResourceUsage::ShaderRead);
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.PushConstants(&copy, sizeof(copy));
	cmd_buf.Dispatch(1, 1, 1);
	cmd_buf.Barrier(destination, ResourceUsage::ComputeWrite, ResourceUsage::TransferSrc);
	SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(ReadBuffer(ctx, destination), (std::vector<u32>{ 5 }));
}
