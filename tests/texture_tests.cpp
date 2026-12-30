#include <gtest/gtest.h>
#include <lutra-gfx/CommandBuffer.h>
#include <lutra-gfx/ComputePipeline.h>
#include <lutra-gfx/GraphicsContext.h>
#include <lutra-gfx/GraphicsPipeline.h>
#include <lutra-gfx/HdrImage.h>
#include <lutra-gfx/Image.h>
#include <lutra-gfx/RenderTarget.h>
#include <lutra-gfx/Texture.h>
#include "internal/GraphicsContextInternal.h"
#include "TextureSampling.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

using namespace lgx;

namespace
{
	template <typename Texel>
	Texture CreateSingleTexelTexture(GraphicsContext& ctx, TextureFormat format, const Texel& texel)
	{
		Texture texture(ctx, { .width = 1, .height = 1, .format = format });
		CommandBuffer cmd_buf(ctx);
		cmd_buf.ScheduleUpload(texel.data(), texture);
		SubmitAndWait(ctx, cmd_buf);
		return texture;
	}

	std::vector<uint8_t> DownloadMip(GraphicsContext& ctx, Texture& texture, u32 mip)
	{
		const u32 texel_count = CalculateMipSize(texture.Width(), mip) * CalculateMipSize(texture.Height(), mip);
		std::vector<uint8_t> texels(static_cast<size_t>(texel_count) * TextureFormatSize(texture.Format()));
		Download(ctx, texture, texels.data(), mip);
		return texels;
	}
}

TEST(Texture, Download_OfATextureMadeFromAnImage_GivesTheImage)
{
	GraphicsContext ctx("Test context");
	Image image(3, 2);
	for (u32 i = 0; i < 3 * 2 * 4; i++)
	{
		image.SetData(i, static_cast<char>(i * 10));
	}

	Texture texture(ctx, image);

	const std::vector<uint8_t> texels = DownloadMip(ctx, texture, 0);
	EXPECT_EQ(texels, std::vector<uint8_t>(image.GetDataPtr(), image.GetDataPtr() + texels.size()));
	EXPECT_EQ(texture.Format(), TextureFormat::RGBA8);
	EXPECT_EQ(texture.MipCount(), 1u);
}

class TextureOfFormat : public testing::TestWithParam<TextureFormat>
{
};

TEST_P(TextureOfFormat, UploadDownloadRoundTrip_EveryMip)
{
	GraphicsContext ctx("Test context");
	Texture texture(ctx, { .width = 7, .height = 4, .format = GetParam(), .mip_count = CalculateMipCount(7, 4) });
	ASSERT_EQ(texture.MipCount(), 3u);

	std::vector<std::vector<uint8_t>> mips{};
	CommandBuffer cmd_buf(ctx);
	for (u32 mip = 0; mip < texture.MipCount(); mip++)
	{
		const u32 texel_count = CalculateMipSize(7, mip) * CalculateMipSize(4, mip);
		std::vector<uint8_t> texels(static_cast<size_t>(texel_count) * TextureFormatSize(GetParam()));
		for (size_t i = 0; i < texels.size(); i++)
		{
			texels[i] = static_cast<uint8_t>(mip * 40 + i % 100);
		}
		cmd_buf.ScheduleUpload(texels.data(), texture, mip);
		mips.push_back(std::move(texels));
	}
	SubmitAndWait(ctx, cmd_buf);

	for (u32 mip = 0; mip < texture.MipCount(); mip++)
	{
		EXPECT_EQ(DownloadMip(ctx, texture, mip), mips[mip]) << "mip " << mip;
	}
}

static std::string FormatName(const testing::TestParamInfo<TextureFormat>& test)
{
	switch (test.param)
	{
	case TextureFormat::R8Unorm: return "R8Unorm";
	case TextureFormat::R8Snorm: return "R8Snorm";
	case TextureFormat::R16Float: return "R16Float";
	case TextureFormat::R32Float: return "R32Float";
	case TextureFormat::RG16Float: return "RG16Float";
	case TextureFormat::RGBA8: return "RGBA8";
	case TextureFormat::BGRA8: return "BGRA8";
	case TextureFormat::RGBA8Srgb: return "RGBA8Srgb";
	case TextureFormat::RGBA8Snorm: return "RGBA8Snorm";
	case TextureFormat::RGBA16Float: return "RGBA16Float";
	case TextureFormat::RGBA32Float: return "RGBA32Float";
	}
	return "Unknown";
}

INSTANTIATE_TEST_SUITE_P(Texture, TextureOfFormat, testing::Values(
	TextureFormat::R8Unorm, TextureFormat::R8Snorm, TextureFormat::R16Float, TextureFormat::R32Float, TextureFormat::RG16Float,
	TextureFormat::RGBA8, TextureFormat::BGRA8, TextureFormat::RGBA8Srgb, TextureFormat::RGBA8Snorm, TextureFormat::RGBA16Float, TextureFormat::RGBA32Float),
	FormatName);

TEST(Texture, Upload_OfAnHdrImage_KeepsLightBrighterThanWhite)
{
	GraphicsContext ctx("Test context");
	HdrImage image(3, 2);
	for (u32 i = 0; i < 3 * 2 * 4; i++)
	{
		image.SetData(i, 1000.5f * static_cast<float>(i));
	}

	Texture texture(ctx, { .width = image.Width(), .height = image.Height(), .format = TextureFormat::RGBA32Float });
	CommandBuffer cmd_buf(ctx);
	cmd_buf.ScheduleUpload(image.GetDataPtr(), texture);
	SubmitAndWait(ctx, cmd_buf);

	std::vector<float> texels(3 * 2 * 4);
	Download(ctx, texture, texels.data());
	EXPECT_EQ(texels, std::vector<float>(image.GetDataPtr(), image.GetDataPtr() + texels.size()));
}

TEST(Texture, ComputeStorageWrite_ToOneMip_LeavesTheOthersAlone)
{
	GraphicsContext ctx("Test context");
	Texture texture(ctx, { .width = 8, .height = 4, .format = TextureFormat::RGBA16Float, .mip_count = 2, .storage = true });
	const std::vector<uint8_t> first_mip(8 * 4 * 8, 17);
	const u32 image_index = texture.StorageIndex(1);
	ComputePipeline pipeline = CreateComputePipeline(ctx, "TextureFill", sizeof(image_index));

	CommandBuffer cmd_buf(ctx);
	cmd_buf.ScheduleUpload(first_mip.data(), texture);
	cmd_buf.Barrier(texture, ResourceUsage::TransferDst, ResourceUsage::ComputeWrite);
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.PushConstants(&image_index, sizeof(image_index));
	cmd_buf.Dispatch(1, 1, 1);
	cmd_buf.Barrier(texture, ResourceUsage::ComputeWrite, ResourceUsage::TransferSrc);
	SubmitAndWait(ctx, cmd_buf);

	/* The shader writes (x, y, 0.5, -2) */
	constexpr std::array<uint16_t, 4> half_floats_of_0_to_3 = { 0x0000, 0x3C00, 0x4000, 0x4200 };
	std::array<uint16_t, 4 * 2 * 4> second_mip{};
	Download(ctx, texture, second_mip.data(), 1);
	for (u32 y = 0; y < 2; y++)
	{
		for (u32 x = 0; x < 4; x++)
		{
			const uint16_t* texel = &second_mip[(y * 4 + x) * 4];
			EXPECT_EQ(texel[0], half_floats_of_0_to_3[x]);
			EXPECT_EQ(texel[1], half_floats_of_0_to_3[y]);
			EXPECT_EQ(texel[2], 0x3800);
			EXPECT_EQ(texel[3], 0xC000);
		}
	}
	EXPECT_EQ(DownloadMip(ctx, texture, 0), first_mip);
}

TEST(TextureDeathTest, StorageOfAFormatThatCanNotBeWritten_ReportsTheFormat)
{
	GraphicsContext ctx("Test context");
	const TextureDescription description{ .width = 1, .height = 1, .format = TextureFormat::RGBA8Srgb, .storage = true };

	EXPECT_DEATH(Texture(ctx, description), "The GPU does not support compute shaders that write to textures with the format R8G8B8A8Srgb");
}

TEST(Texture, Sampling_OfAnSrgbTexture_GivesLinearColorsAndTheSameAlpha)
{
	GraphicsContext ctx("Test context");
	Texture texture = CreateSingleTexelTexture(ctx, TextureFormat::RGBA8Srgb, std::array<uint8_t, 4>{ 0, 128, 255, 128 });

	const std::array<float, 4> color = SampleInTheMiddle(ctx, texture, ResourceUsage::TransferDst, point_clamp, 0.0f);

	constexpr float tolerance = 0.005f;
	EXPECT_NEAR(color[0], 0.0f, tolerance);
	EXPECT_NEAR(color[1], 0.216f, tolerance);
	EXPECT_NEAR(color[2], 1.0f, tolerance);
	EXPECT_NEAR(color[3], 0.502f, tolerance);
}

TEST(Texture, Sampling_OfASnormTexture_GivesNegativeValues)
{
	GraphicsContext ctx("Test context");
	Texture texture = CreateSingleTexelTexture(ctx, TextureFormat::RGBA8Snorm, std::array<int8_t, 4>{ -127, 0, 127, -64 });

	const std::array<float, 4> color = SampleInTheMiddle(ctx, texture, ResourceUsage::TransferDst, point_clamp, 0.0f);

	constexpr float tolerance = 0.005f;
	EXPECT_NEAR(color[0], -1.0f, tolerance);
	EXPECT_NEAR(color[1], 0.0f, tolerance);
	EXPECT_NEAR(color[2], 1.0f, tolerance);
	EXPECT_NEAR(color[3], -0.504f, tolerance);
}

TEST(Texture, Sampling_BetweenTwoMips_OnlyBlendsWithTheLinearSampler)
{
	GraphicsContext ctx("Test context");
	Texture texture(ctx, { .width = 2, .height = 2, .format = TextureFormat::R8Unorm, .mip_count = 2 });
	const std::vector<uint8_t> first_mip(4, 0);
	const std::vector<uint8_t> second_mip(1, 255);
	CommandBuffer cmd_buf(ctx);
	cmd_buf.ScheduleUpload(first_mip.data(), texture, 0);
	cmd_buf.ScheduleUpload(second_mip.data(), texture, 1);
	SubmitAndWait(ctx, cmd_buf);

	const float linear = SampleInTheMiddle(ctx, texture, ResourceUsage::TransferDst, linear_clamp, 0.25f)[0];
	const float point = SampleInTheMiddle(ctx, texture, ResourceUsage::TransferDst, point_clamp, 0.25f)[0];

	EXPECT_NEAR(linear, 0.25f, 0.01f);
	EXPECT_EQ(point, 0.0f);
}

TEST(Texture, GenerateMips_AveragesTheMipBefore_DownToASingleTexel)
{
	GraphicsContext ctx("Test context");
	Texture texture(ctx, { .width = 4, .height = 2, .format = TextureFormat::R8Unorm, .mip_count = CalculateMipCount(4, 2) });
	const std::vector<uint8_t> first_mip = {
		0, 40, 100, 120,
		40, 80, 140, 200,
	};

	CommandBuffer cmd_buf(ctx);
	cmd_buf.ScheduleUpload(first_mip.data(), texture);
	cmd_buf.GenerateMips(texture);
	SubmitAndWait(ctx, cmd_buf);

	constexpr int rounding = 1;
	const std::vector<uint8_t> second_mip = DownloadMip(ctx, texture, 1);
	ASSERT_EQ(second_mip.size(), 2u);
	EXPECT_NEAR(second_mip[0], 40, rounding);
	EXPECT_NEAR(second_mip[1], 140, rounding);
	EXPECT_NEAR(DownloadMip(ctx, texture, 2)[0], 90, rounding);
	EXPECT_EQ(DownloadMip(ctx, texture, 0), first_mip);
}

TEST(Texture, GenerateMips_OfAnSrgbTexture_AveragesTheLight)
{
	GraphicsContext ctx("Test context");
	Texture texture(ctx, { .width = 2, .height = 1, .format = TextureFormat::RGBA8Srgb, .mip_count = 2 });
	const std::vector<uint8_t> black_and_white = { 0, 0, 0, 0, 255, 255, 255, 255 };

	CommandBuffer cmd_buf(ctx);
	cmd_buf.ScheduleUpload(black_and_white.data(), texture);
	cmd_buf.GenerateMips(texture);
	SubmitAndWait(ctx, cmd_buf);

	/* Half of the light is 188 in sRGB, whereas alpha is not a color */
	constexpr int rounding = 1;
	const std::vector<uint8_t> average = DownloadMip(ctx, texture, 1);
	EXPECT_NEAR(average[0], 188, rounding);
	EXPECT_NEAR(average[1], 188, rounding);
	EXPECT_NEAR(average[2], 188, rounding);
	EXPECT_NEAR(average[3], 128, rounding);
}

TEST(Texture, SampledAtALowAngle_WithALinearSampler_StaysSharp)
{
	GraphicsContext ctx("Test context");
	if (!ctx.internal->physical_device.getFeatures().samplerAnisotropy)
	{
		GTEST_SKIP() << "The device does not support anisotropic filtering";
	}

	/* The first mip is white and the others are black. A pixel that covers eight texels in one direction and one in the
	   other takes the fourth mip without anisotropic filtering. */
	constexpr u32 size = 64;
	Texture texture(ctx, { .width = size, .height = size, .mip_count = CalculateMipCount(size, size) });
	const std::vector<uint8_t> white(4 * size * size, 255);
	const std::vector<uint8_t> black(4 * size * size, 0);
	CommandBuffer upload_cmd_buf(ctx);
	for (u32 mip = 0; mip < texture.MipCount(); mip++)
	{
		upload_cmd_buf.ScheduleUpload(mip == 0 ? white.data() : black.data(), texture, mip);
	}
	upload_cmd_buf.Barrier(texture, ResourceUsage::TransferDst, ResourceUsage::ShaderRead);
	SubmitAndWait(ctx, upload_cmd_buf);

	const std::string vs_path = std::string(TESTS_SHADER_DIR) + "/SampleAtLowAngle.vs.spv";
	const std::string ps_path = std::string(TESTS_SHADER_DIR) + "/SampleAtLowAngle.ps.spv";
	GraphicsPipelineInfo pipeline_info{};
	pipeline_info.vs_name = vs_path.c_str();
	pipeline_info.ps_name = ps_path.c_str();
	pipeline_info.push_constant_size = sizeof(std::array<u32, 2>);
	GraphicsPipeline pipeline(ctx, pipeline_info);

	for (const u32 sampler_index : { linear_clamp, linear_wrap })
	{
		constexpr u32 target_size = 4;
		RenderTarget render_target(ctx, target_size, target_size);
		const std::array<u32, 2> constants{ texture.Index(), sampler_index };
		CommandBuffer cmd_buf(ctx);
		cmd_buf.BeginRendering({ .color_targets = { { .view = render_target.DefaultView() } }, .width = target_size, .height = target_size });
		cmd_buf.BindPipeline(pipeline);
		cmd_buf.PushConstants(constants.data(), sizeof(constants));
		cmd_buf.Draw(3, 1);
		cmd_buf.EndRendering();
		cmd_buf.Barrier(render_target, ResourceUsage::ColorAttachment, ResourceUsage::TransferSrc);
		SubmitAndWait(ctx, cmd_buf);
		std::vector<uint8_t> pixels(4 * target_size * target_size);
		Download(ctx, render_target, pixels.data());

		EXPECT_GT(pixels[0], 200) << "sampler " << sampler_index;
	}
}
