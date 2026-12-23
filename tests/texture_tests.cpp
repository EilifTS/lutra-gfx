#include <gtest/gtest.h>
#include <lutra-gfx/Buffer.h>
#include <lutra-gfx/CommandBuffer.h>
#include <lutra-gfx/ComputePipeline.h>
#include <lutra-gfx/GraphicsContext.h>
#include <lutra-gfx/Image.h>
#include <lutra-gfx/Texture.h>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

using namespace lgx;

namespace
{
	/* The indices are those of the constants in Bindless.hlsli */
	constexpr u32 linear_clamp = 0;
	constexpr u32 point_clamp = 2;

	ComputePipeline CreateComputePipeline(GraphicsContext& ctx, const std::string& shader, u32 push_constant_size)
	{
		const std::string path = std::string(TESTS_SHADER_DIR) + "/" + shader + ".cs.spv";
		ComputePipelineInfo pipeline_info{};
		pipeline_info.cs_name = path.c_str();
		pipeline_info.push_constant_size = push_constant_size;
		return ComputePipeline(ctx, pipeline_info);
	}

	/* The texture has to have been written by a transfer */
	std::array<float, 4> SampleInTheMiddle(GraphicsContext& ctx, Texture& texture, u32 sampler_index, float mip)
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
		cmd_buf.Barrier(texture, ResourceUsage::TransferDst, ResourceUsage::ShaderRead);
		cmd_buf.BindPipeline(pipeline);
		cmd_buf.PushConstants(&constants, sizeof(constants));
		cmd_buf.Dispatch(1, 1, 1);
		cmd_buf.Barrier(results, ResourceUsage::ComputeWrite, ResourceUsage::TransferSrc);
		SubmitAndWait(ctx, cmd_buf);

		std::array<float, 4> color{};
		Download(ctx, results, color.data(), sizeof(color));
		return color;
	}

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
	case TextureFormat::RGBA8Srgb: return "RGBA8Srgb";
	case TextureFormat::RGBA8Snorm: return "RGBA8Snorm";
	case TextureFormat::RGBA16Float: return "RGBA16Float";
	case TextureFormat::RGBA32Float: return "RGBA32Float";
	}
	return "Unknown";
}

INSTANTIATE_TEST_SUITE_P(Texture, TextureOfFormat, testing::Values(
	TextureFormat::R8Unorm, TextureFormat::R8Snorm, TextureFormat::R16Float, TextureFormat::R32Float, TextureFormat::RG16Float,
	TextureFormat::RGBA8, TextureFormat::RGBA8Srgb, TextureFormat::RGBA8Snorm, TextureFormat::RGBA16Float, TextureFormat::RGBA32Float),
	FormatName);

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

	EXPECT_DEATH(Texture(ctx, description), "The GPU does not support textures with the format R8G8B8A8Srgb and storage");
}

TEST(Texture, Sampling_OfAnSrgbTexture_GivesLinearColorsAndTheSameAlpha)
{
	GraphicsContext ctx("Test context");
	Texture texture = CreateSingleTexelTexture(ctx, TextureFormat::RGBA8Srgb, std::array<uint8_t, 4>{ 0, 128, 255, 128 });

	const std::array<float, 4> color = SampleInTheMiddle(ctx, texture, point_clamp, 0.0f);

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

	const std::array<float, 4> color = SampleInTheMiddle(ctx, texture, point_clamp, 0.0f);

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

	const float linear = SampleInTheMiddle(ctx, texture, linear_clamp, 0.25f)[0];
	const float point = SampleInTheMiddle(ctx, texture, point_clamp, 0.25f)[0];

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
