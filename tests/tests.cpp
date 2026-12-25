#include <gtest/gtest.h>
#include <lutra-gfx/GraphicsContext.h>
#include <lutra-gfx/Buffer.h>
#include <lutra-gfx/CommandBuffer.h>
#include <lutra-gfx/RenderTarget.h>
#include <lutra-gfx/ComputePipeline.h>
#include <lutra-gfx/HdrImage.h>
#include <lutra-gfx/Image.h>
#include <lutra-gfx/Texture3D.h>
#include <lutra-gfx/Texture.h>
#include <lutra-gfx/GraphicsPipeline.h>
#include <lutra-gfx/DepthStencilBuffer.h>
#include <lutra-gfx/FrameManager.h>
#include "shaders/PushConstants.cs.h"
#include <array>
#include <vector>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <type_traits>

template <typename T>
constexpr bool is_move_only = !std::is_copy_constructible_v<T> && !std::is_copy_assignable_v<T>
	&& std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>;

static_assert(is_move_only<lgx::Buffer>);
static_assert(is_move_only<lgx::CommandBuffer>);
static_assert(is_move_only<lgx::ComputePipeline>);
static_assert(is_move_only<lgx::DepthStencilBuffer>);
static_assert(is_move_only<lgx::FrameManager>);
static_assert(is_move_only<lgx::GraphicsContext>);
static_assert(is_move_only<lgx::GraphicsPipeline>);
static_assert(is_move_only<lgx::RenderTarget>);
static_assert(is_move_only<lgx::Texture>);
static_assert(is_move_only<lgx::Texture3D>);

TEST(Graphics, CreateContext)
{
	lgx::GraphicsContext ctx("Test context");
	(void)ctx;
}

TEST(Graphics, BufferUploadDownloadRoundTrip)
{
	lgx::GraphicsContext ctx("Test context");

	constexpr uint32_t element_count = 64;
	std::vector<uint32_t> src_data(element_count);
	for (uint32_t i = 0; i < element_count; i++)
	{
		src_data[i] = i * 7 + 1;
	}

	lgx::Buffer buffer(ctx, src_data.size() * sizeof(uint32_t), lgx::BufferType::StorageBuffer);

	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.ScheduleUpload(src_data.data(), src_data.size() * sizeof(uint32_t), buffer);
	lgx::SubmitAndWait(ctx, cmd_buf);

	std::vector<uint32_t> readback_data(element_count, 0);
	lgx::Download(ctx, buffer, readback_data.data(), readback_data.size() * sizeof(uint32_t));

	EXPECT_EQ(src_data, readback_data);
}

TEST(Graphics, RenderTargetClearAndDownload)
{
	lgx::GraphicsContext ctx("Test context");

	constexpr uint32_t width = 8;
	constexpr uint32_t height = 8;

	lgx::RenderTarget rt(ctx, width, height);
	EXPECT_EQ(rt.Width(), width);
	EXPECT_EQ(rt.Height(), height);

	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.BeginRendering({ .color_targets = { { .view = rt.DefaultView(), .clear_color = lgx::Color{} } }, .width = width, .height = height });
	cmd_buf.EndRendering();
	cmd_buf.Barrier(rt, lgx::ResourceUsage::ColorAttachment, lgx::ResourceUsage::TransferSrc);
	lgx::SubmitAndWait(ctx, cmd_buf);

	std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4, 0xAA);
	lgx::Download(ctx, rt, pixels.data());

	/* The default color is (0,0,0,1) -> RGBA8 (0,0,0,255) */
	for (uint32_t i = 0; i < width * height; i++)
	{
		EXPECT_EQ(pixels[i * 4 + 0], 0);
		EXPECT_EQ(pixels[i * 4 + 1], 0);
		EXPECT_EQ(pixels[i * 4 + 2], 0);
		EXPECT_EQ(pixels[i * 4 + 3], 255);
	}
}

TEST(Graphics, ComputeDoubleBuffer)
{
	lgx::GraphicsContext ctx("Test context");

	constexpr uint32_t element_count = 16;
	std::vector<uint32_t> src_data(element_count);
	for (uint32_t i = 0; i < element_count; i++)
	{
		src_data[i] = i + 1;
	}

	lgx::Buffer buffer(ctx, src_data.size() * sizeof(uint32_t), lgx::BufferType::StorageBuffer);

	lgx::CommandBuffer upload_cmd_buf(ctx);
	upload_cmd_buf.ScheduleUpload(src_data.data(), src_data.size() * sizeof(uint32_t), buffer);
	lgx::SubmitAndWait(ctx, upload_cmd_buf);

	const std::string cs_path = std::string(TESTS_SHADER_DIR) + "/DoubleBuffer.cs.spv";
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_name = cs_path.c_str();
	pipeline_info.push_constant_size = sizeof(uint32_t);
	lgx::ComputePipeline pipeline(ctx, pipeline_info);

	const uint32_t buffer_index = buffer.Index();
	lgx::CommandBuffer compute_cmd_buf(ctx);
	compute_cmd_buf.BindPipeline(pipeline);
	compute_cmd_buf.PushConstants(&buffer_index, sizeof(buffer_index));
	compute_cmd_buf.Dispatch(element_count, 1, 1);
	compute_cmd_buf.Barrier(buffer, lgx::ResourceUsage::ComputeWrite, lgx::ResourceUsage::TransferSrc);
	lgx::SubmitAndWait(ctx, compute_cmd_buf);

	std::vector<uint32_t> readback_data(element_count, 0);
	lgx::Download(ctx, buffer, readback_data.data(), readback_data.size() * sizeof(uint32_t));

	for (uint32_t i = 0; i < element_count; i++)
	{
		EXPECT_EQ(readback_data[i], src_data[i] * 2);
	}
}

TEST(Graphics, ComputeIntegerAtomics)
{
	lgx::GraphicsContext ctx("Test context");

	constexpr uint32_t group_count = 4;
	constexpr uint32_t thread_count = group_count * 64;

	const std::vector<int32_t> zeros(2, 0);
	lgx::Buffer buffer(ctx, zeros.size() * sizeof(int32_t), lgx::BufferType::StorageBuffer);

	const std::string cs_path = std::string(TESTS_SHADER_DIR) + "/AtomicCounter.cs.spv";
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_name = cs_path.c_str();
	pipeline_info.push_constant_size = sizeof(uint32_t);
	lgx::ComputePipeline pipeline(ctx, pipeline_info);

	const uint32_t buffer_index = buffer.Index();
	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.ScheduleUpload(zeros.data(), zeros.size() * sizeof(int32_t), buffer);
	cmd_buf.Barrier(buffer, lgx::ResourceUsage::TransferDst, lgx::ResourceUsage::ComputeReadWrite);
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.PushConstants(&buffer_index, sizeof(buffer_index));
	cmd_buf.Dispatch(group_count, 1, 1);
	cmd_buf.Barrier(buffer, lgx::ResourceUsage::ComputeReadWrite, lgx::ResourceUsage::TransferSrc);
	lgx::SubmitAndWait(ctx, cmd_buf);

	std::vector<int32_t> result(2, 0);
	lgx::Download(ctx, buffer, result.data(), result.size() * sizeof(int32_t));

	/* Every thread adds one to the first counter and its (one based) index to the second */
	EXPECT_EQ(result[0], static_cast<int32_t>(thread_count));
	EXPECT_EQ(result[1], static_cast<int32_t>(thread_count * (thread_count + 1) / 2));
}

TEST(Graphics, OptionalFeaturesAreOffByDefault)
{
	lgx::GraphicsContext ctx("Test context");
	EXPECT_FALSE(ctx.EnabledFeatures().shader_buffer_float_atomic_add);

	lgx::GraphicsContext ctx_no_request("Test context", lgx::GraphicsFeatures{});
	EXPECT_FALSE(ctx_no_request.EnabledFeatures().shader_buffer_float_atomic_add);
}

/* Optional feature, so this test is skipped on GPUs without it */
TEST(Graphics, ComputeFloatAtomicAdd)
{
	lgx::GraphicsFeatures features{};
	features.shader_buffer_float_atomic_add = true;
	lgx::GraphicsContext ctx("Test context", features);
	if (!ctx.EnabledFeatures().shader_buffer_float_atomic_add)
	{
		GTEST_SKIP() << "The GPU does not support atomic float add on storage buffers";
	}

	constexpr uint32_t group_count = 4;
	constexpr uint32_t thread_count = group_count * 64;

	const std::vector<float> zeros(2, 0.0f);
	lgx::Buffer buffer(ctx, zeros.size() * sizeof(float), lgx::BufferType::StorageBuffer);

	const std::string cs_path = std::string(TESTS_SHADER_DIR) + "/FloatAtomicAdd.cs.spv";
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_name = cs_path.c_str();
	pipeline_info.push_constant_size = sizeof(uint32_t);
	lgx::ComputePipeline pipeline(ctx, pipeline_info);

	const uint32_t buffer_index = buffer.Index();
	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.ScheduleUpload(zeros.data(), zeros.size() * sizeof(float), buffer);
	cmd_buf.Barrier(buffer, lgx::ResourceUsage::TransferDst, lgx::ResourceUsage::ComputeReadWrite);
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.PushConstants(&buffer_index, sizeof(buffer_index));
	cmd_buf.Dispatch(group_count, 1, 1);
	cmd_buf.Barrier(buffer, lgx::ResourceUsage::ComputeReadWrite, lgx::ResourceUsage::TransferSrc);
	lgx::SubmitAndWait(ctx, cmd_buf);

	std::vector<float> result(2, 0.0f);
	lgx::Download(ctx, buffer, result.data(), result.size() * sizeof(float));

	/* Every thread adds 0.5 to the first sum and its index to the second. All partial sums are
	   exact in a float, so the order the threads run in does not matter. */
	EXPECT_EQ(result[0], 0.5f * thread_count);
	EXPECT_EQ(result[1], static_cast<float>(thread_count * (thread_count - 1) / 2));
}

/* A simulation step needs a handful of dispatches, each with its own pipeline bind, so a frame can easily have
   hundreds of them. */
TEST(Graphics, ComputeManyDispatches)
{
	lgx::GraphicsContext ctx("Test context");

	constexpr uint32_t dispatch_count = 500;
	constexpr uint32_t thread_count = 64;

	const std::vector<int32_t> zeros(2, 0);
	lgx::Buffer buffer(ctx, zeros.size() * sizeof(int32_t), lgx::BufferType::StorageBuffer);

	const std::string cs_path = std::string(TESTS_SHADER_DIR) + "/AtomicCounter.cs.spv";
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_name = cs_path.c_str();
	pipeline_info.push_constant_size = sizeof(uint32_t);
	lgx::ComputePipeline pipeline(ctx, pipeline_info);

	const uint32_t buffer_index = buffer.Index();
	lgx::CommandBuffer cmd_buf(ctx);

	/* Record the same work twice, with a reset in between, to make sure a command buffer can be reused */
	for (uint32_t round = 0; round < 2; round++)
	{
		cmd_buf.Reset();
		cmd_buf.ScheduleUpload(zeros.data(), zeros.size() * sizeof(int32_t), buffer);
		cmd_buf.Barrier(buffer, lgx::ResourceUsage::TransferDst, lgx::ResourceUsage::ComputeReadWrite);
		for (uint32_t i = 0; i < dispatch_count; i++)
		{
			cmd_buf.BindPipeline(pipeline);
			cmd_buf.PushConstants(&buffer_index, sizeof(buffer_index));
			cmd_buf.Dispatch(1, 1, 1);
			cmd_buf.Barrier(buffer, lgx::ResourceUsage::ComputeReadWrite, lgx::ResourceUsage::ComputeReadWrite);
		}
		cmd_buf.Barrier(buffer, lgx::ResourceUsage::ComputeReadWrite, lgx::ResourceUsage::TransferSrc);
		lgx::SubmitAndWait(ctx, cmd_buf);

		std::vector<int32_t> result(2, 0);
		lgx::Download(ctx, buffer, result.data(), result.size() * sizeof(int32_t));

		EXPECT_EQ(result[0], static_cast<int32_t>(dispatch_count * thread_count));
		EXPECT_EQ(result[1], static_cast<int32_t>(dispatch_count * thread_count * (thread_count + 1) / 2));
	}
}

TEST(GraphicsDeathTest, BufferTooLargeForTheGpu_ReportsTheFailedCall)
{
	lgx::GraphicsContext ctx("Test context");
	const uint64_t petabyte = uint64_t(1) << 50;

	EXPECT_DEATH(lgx::Buffer(ctx, petabyte, lgx::BufferType::StorageBuffer), "A Vulkan call failed with Error.* at .*VMACreateBuffer");
}

TEST(Image, SaveThenLoad_GivesTheSameImage)
{
	lgx::Image image(5, 3);
	for (uint32_t i = 0; i < 5 * 3 * 4; i++)
	{
		image.SetData(i, static_cast<char>(i * 17));
	}

	const std::string path = (std::filesystem::temp_directory_path() / "lutra_gfx_image_test.png").string();
	ASSERT_TRUE(image.Save(path.c_str()));

	lgx::Image loaded;
	ASSERT_TRUE(loaded.Load(path.c_str()));
	std::filesystem::remove(path);

	ASSERT_EQ(loaded.Width(), 5u);
	ASSERT_EQ(loaded.Height(), 3u);
	for (uint32_t i = 0; i < 5 * 3 * 4; i++)
	{
		EXPECT_EQ(loaded.GetData(i), image.GetData(i)) << "byte " << i;
	}
}

TEST(Image, Save_ToAFolderThatDoesNotExist_ReturnsFalse)
{
	const lgx::Image image(2, 2);

	const std::string path = (std::filesystem::temp_directory_path() / "lutra_gfx_missing_folder" / "image.png").string();
	EXPECT_FALSE(image.Save(path.c_str()));
}

TEST(Image, Load_OfAFileThatDoesNotExist_ReturnsFalse)
{
	lgx::Image image;

	EXPECT_FALSE(image.Load("lutra_gfx_missing_image.png"));
}

TEST(Image, Load_OfAFolder_ReturnsFalse)
{
	lgx::Image image;

	EXPECT_FALSE(image.Load(std::filesystem::temp_directory_path().string().c_str()));
}

TEST(Image, Load_OfATruncatedPng_ReturnsFalseAndKeepsTheImage)
{
	const std::string path = (std::filesystem::temp_directory_path() / "lutra_gfx_truncated_image_test.png").string();
	ASSERT_TRUE(lgx::Image(64, 64).Save(path.c_str()));
	std::filesystem::resize_file(path, std::filesystem::file_size(path) / 2);

	lgx::Image image(5, 3);
	const bool loaded = image.Load(path.c_str());
	std::filesystem::remove(path);

	EXPECT_FALSE(loaded);
	EXPECT_EQ(image.Width(), 5u);
	EXPECT_EQ(image.Height(), 3u);
}

TEST(Image, Load_OfAJpg_ConvertsItToRgba)
{
	lgx::Image image;

	ASSERT_TRUE(image.Load(TESTS_IMAGE_DIR "/RedAndBlue.jpg"));

	ASSERT_EQ(image.Width(), 32u);
	ASSERT_EQ(image.Height(), 16u);
	const auto expect_color = [&image](uint32_t x, uint32_t y, std::array<int, 4> expected)
	{
		constexpr int compression_error = 8;
		for (uint32_t channel = 0; channel < 4; channel++)
		{
			const int value = static_cast<uint8_t>(image.GetData(4 * (y * image.Width() + x) + channel));
			EXPECT_NEAR(value, expected[channel], compression_error) << "channel " << channel;
		}
	};
	expect_color(4, 8, { 255, 0, 0, 255 });
	expect_color(27, 8, { 0, 0, 255, 255 });
}

TEST(Image, LoadFromMemory_GivesTheSameAsTheFile)
{
	const char* path = TESTS_IMAGE_DIR "/RedAndBlue.jpg";
	std::ifstream file(path, std::ios::binary);
	const std::vector<char> file_content(std::istreambuf_iterator<char>(file), {});
	lgx::Image from_file;
	ASSERT_TRUE(from_file.Load(path));

	lgx::Image from_memory;
	ASSERT_TRUE(from_memory.LoadFromMemory(file_content.data(), file_content.size()));

	ASSERT_EQ(from_memory.Width(), from_file.Width());
	ASSERT_EQ(from_memory.Height(), from_file.Height());
	EXPECT_EQ(std::memcmp(from_memory.GetDataPtr(), from_file.GetDataPtr(), 4 * from_file.Width() * from_file.Height()), 0);
}

TEST(Image, LoadFromMemory_OfSomethingElse_ReturnsFalseAndKeepsTheImage)
{
	const std::string text = "This is not an image";
	lgx::Image image(5, 3);

	EXPECT_FALSE(image.LoadFromMemory(text.data(), text.size()));
	EXPECT_FALSE(image.LoadFromMemory(nullptr, 0));
	EXPECT_EQ(image.Width(), 5u);
	EXPECT_EQ(image.Height(), 3u);
}

TEST(Image, Save_OfAnEmptyImage_ReturnsFalse)
{
	const std::string path = (std::filesystem::temp_directory_path() / "lutra_gfx_empty_image_test.png").string();

	EXPECT_FALSE(lgx::Image().Save(path.c_str()));
}

/* A Radiance file. Its pixels are red, green and blue in 256ths, and then the exponent of a power of two to multiply them
   with, plus 128. */
static std::string create_hdr_file(int width, int height, const std::vector<uint8_t>& pixels)
{
	const std::string header = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y " + std::to_string(height) + " +X " + std::to_string(width) + "\n";
	return header + std::string(pixels.begin(), pixels.end());
}

/* Starts a row, and then repeats the red, green, blue and exponent of a pixel for all of it */
static std::vector<uint8_t> create_compressed_row(uint8_t width, const std::array<uint8_t, 4>& pixel)
{
	const uint8_t repeat = 128 + width;
	return { 2, 2, 0, width, repeat, pixel[0], repeat, pixel[1], repeat, pixel[2], repeat, pixel[3] };
}

TEST(HdrImage, Load_GivesColorsThatAreBrighterThanWhite)
{
	const std::string path = (std::filesystem::temp_directory_path() / "lutra_gfx_hdr_image_test.hdr").string();
	std::ofstream(path, std::ios::binary) << create_hdr_file(2, 1, { 128, 64, 0, 129, 128, 128, 192, 138 });

	lgx::HdrImage image;
	const bool loaded = image.Load(path.c_str());
	std::filesystem::remove(path);

	ASSERT_TRUE(loaded);
	ASSERT_EQ(image.Width(), 2u);
	ASSERT_EQ(image.Height(), 1u);
	const std::array<float, 8> expected = { 1.0f, 0.5f, 0.0f, 1.0f, 512.0f, 512.0f, 768.0f, 1.0f };
	const std::array<float, 8> rounding_errors = { 0.01f, 0.01f, 0.01f, 0.0f, 4.0f, 4.0f, 4.0f, 0.0f };
	for (uint32_t i = 0; i < 8; i++)
	{
		EXPECT_NEAR(image.GetData(i), expected[i], rounding_errors[i]) << "value " << i;
	}
}

TEST(HdrImage, LoadFromMemory_OfACompressedFile_StartsWithTheTopRow)
{
	constexpr uint8_t width = 8;
	std::vector<uint8_t> rows = create_compressed_row(width, { 128, 0, 0, 130 });
	const std::vector<uint8_t> second_row = create_compressed_row(width, { 0, 128, 0, 128 });
	rows.insert(rows.end(), second_row.begin(), second_row.end());
	const std::string file = create_hdr_file(width, 2, rows);

	lgx::HdrImage image;
	ASSERT_TRUE(image.LoadFromMemory(file.data(), file.size()));

	ASSERT_EQ(image.Width(), width);
	ASSERT_EQ(image.Height(), 2u);
	for (uint32_t x = 0; x < width; x++)
	{
		EXPECT_NEAR(image.GetData(4 * x), 2.0f, 0.01f) << "column " << x;
		EXPECT_NEAR(image.GetData(4 * (width + x) + 1), 0.5f, 0.01f) << "column " << x;
	}
}

TEST(HdrImage, LoadFromMemory_OfATruncatedFile_ReturnsFalseAndKeepsTheImage)
{
	const std::string without_last_row = create_hdr_file(8, 2, create_compressed_row(8, { 128, 0, 0, 130 }));
	const std::string whole = create_hdr_file(8, 1, create_compressed_row(8, { 128, 0, 0, 130 }));
	lgx::HdrImage image(5, 3);

	EXPECT_FALSE(image.LoadFromMemory(without_last_row.data(), without_last_row.size()));
	EXPECT_FALSE(image.LoadFromMemory(whole.data(), whole.size() - 1));
	EXPECT_FALSE(image.LoadFromMemory(nullptr, 0));
	EXPECT_EQ(image.Width(), 5u);
	EXPECT_EQ(image.Height(), 3u);
}

/* These have no more than 256 steps from black to white, so there is nothing brighter in them */
TEST(HdrImage, Load_OfAJpg_ReturnsFalse)
{
	lgx::HdrImage image;

	EXPECT_FALSE(image.Load(TESTS_IMAGE_DIR "/RedAndBlue.jpg"));
}

TEST(HdrImage, Load_OfAFileThatDoesNotExist_ReturnsFalse)
{
	lgx::HdrImage image;

	EXPECT_FALSE(image.Load("lutra_gfx_missing_image.hdr"));
}

TEST(Image, LoadFromMemory_OfAnHdrFile_ReturnsFalse)
{
	const std::string file = create_hdr_file(1, 1, { 128, 64, 0, 129 });
	lgx::Image image;

	EXPECT_FALSE(image.LoadFromMemory(file.data(), file.size()));
}

TEST(ShaderDeathTest, MissingFile_ReportsThePath)
{
	lgx::GraphicsContext ctx("Test context");
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_name = "lutra_gfx_missing_shader.spv";

	EXPECT_DEATH(lgx::ComputePipeline(ctx, pipeline_info), "Could not read the shader lutra_gfx_missing_shader.spv");
}

TEST(ShaderDeathTest, FileThatIsNotSpirv_ReportsThePath)
{
	lgx::GraphicsContext ctx("Test context");
	const std::string hlsl_path = std::string(TESTS_SHADER_DIR) + "/PushConstants.hlsl";
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_name = hlsl_path.c_str();

	EXPECT_DEATH(lgx::ComputePipeline(ctx, pipeline_info), "The shader is not valid SPIR-V: .*PushConstants.hlsl");
}

TEST(ShaderDeathTest, CodeThatIsNotSpirv_IsReported)
{
	lgx::GraphicsContext ctx("Test context");
	const unsigned char not_spirv[8] = {};
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_code = not_spirv;

	EXPECT_DEATH(lgx::ComputePipeline(ctx, pipeline_info), "The shader is not valid SPIR-V: the code in memory");
}

TEST(ShaderDeathTest, NeitherPathNorCode_IsReported)
{
	lgx::GraphicsContext ctx("Test context");

	EXPECT_DEATH(lgx::ComputePipeline(ctx, lgx::ComputePipelineInfo{}), "neither a path nor code");
}

TEST(Texture3D, MipHelpers_CountDownToASingleTexel)
{
	EXPECT_EQ(lgx::CalculateMipCount(8, 4, 2), 4u);
	EXPECT_EQ(lgx::CalculateMipCount(1, 1, 1), 1u);
	EXPECT_EQ(lgx::CalculateMipCount(128, 128, 1), 8u);
	EXPECT_EQ(lgx::CalculateMipSize(8, 1), 4u);
	EXPECT_EQ(lgx::CalculateMipSize(2, 3), 1u);
}

TEST(Texture3D, UploadDownloadRoundTrip_EveryMip)
{
	lgx::GraphicsContext ctx("Test context");

	lgx::Texture3DDescription description{};
	description.width = 8;
	description.height = 4;
	description.depth = 2;
	description.format = lgx::TextureFormat::RGBA8;
	description.mip_count = lgx::CalculateMipCount(description.width, description.height, description.depth);
	lgx::Texture3D texture(ctx, description);
	EXPECT_EQ(texture.Width(), 8u);
	EXPECT_EQ(texture.Height(), 4u);
	EXPECT_EQ(texture.Depth(), 2u);
	EXPECT_EQ(texture.MipCount(), 4u);

	std::vector<std::vector<uint8_t>> mips;
	lgx::CommandBuffer cmd_buf(ctx);
	for (uint32_t mip = 0; mip < texture.MipCount(); mip++)
	{
		const uint32_t texel_count = lgx::CalculateMipSize(description.width, mip) * lgx::CalculateMipSize(description.height, mip) * lgx::CalculateMipSize(description.depth, mip);
		std::vector<uint8_t> data(texel_count * 4);
		for (size_t i = 0; i < data.size(); i++)
		{
			data[i] = static_cast<uint8_t>(mip * 50 + i);
		}
		cmd_buf.ScheduleUpload(data.data(), texture, mip);
		mips.push_back(std::move(data));
	}
	lgx::SubmitAndWait(ctx, cmd_buf);

	for (uint32_t mip = 0; mip < texture.MipCount(); mip++)
	{
		std::vector<uint8_t> readback(mips[mip].size(), 0);
		lgx::Download(ctx, texture, readback.data(), mip);
		EXPECT_EQ(readback, mips[mip]) << "mip " << mip;
	}
}

TEST(Texture3D, ComputeStorageWrite_ToOneMip_LeavesTheOthersAlone)
{
	lgx::GraphicsContext ctx("Test context");

	lgx::Texture3DDescription description{};
	description.width = 8;
	description.height = 4;
	description.depth = 4;
	description.format = lgx::TextureFormat::R32Float;
	description.mip_count = lgx::CalculateMipCount(description.width, description.height, description.depth);
	description.storage = true;
	lgx::Texture3D texture(ctx, description);

	const std::string cs_path = std::string(TESTS_SHADER_DIR) + "/Texture3DFill.cs.spv";
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_name = cs_path.c_str();
	pipeline_info.push_constant_size = sizeof(uint32_t);
	lgx::ComputePipeline pipeline(ctx, pipeline_info);

	const uint32_t image_index = texture.StorageIndex(1);
	const std::vector<float> mip0_data(8 * 4 * 4, -1.0f);
	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.ScheduleUpload(mip0_data.data(), texture, 0);
	cmd_buf.Barrier(texture, lgx::ResourceUsage::TransferDst, lgx::ResourceUsage::ComputeWrite);
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.PushConstants(&image_index, sizeof(image_index));
	cmd_buf.Dispatch(1, 1, 1);
	cmd_buf.Barrier(texture, lgx::ResourceUsage::ComputeWrite, lgx::ResourceUsage::TransferSrc);
	lgx::SubmitAndWait(ctx, cmd_buf);

	std::vector<float> mip1(4 * 2 * 2, 0.0f);
	lgx::Download(ctx, texture, mip1.data(), 1);
	for (uint32_t z = 0; z < 2; z++)
	{
		for (uint32_t y = 0; y < 2; y++)
		{
			for (uint32_t x = 0; x < 4; x++)
			{
				EXPECT_EQ(mip1[(z * 2 + y) * 4 + x], static_cast<float>(x + 10 * y + 100 * z));
			}
		}
	}

	std::vector<float> mip0(mip0_data.size(), 0.0f);
	lgx::Download(ctx, texture, mip0.data(), 0);
	EXPECT_EQ(mip0, mip0_data);
}

namespace
{
	/* Samples the texture, at the position and mip of every query, in a compute shader with a linear clamp sampler */
	std::vector<float> SampleTexture(lgx::GraphicsContext& ctx, lgx::Texture3D& texture, const std::vector<float>& queries_xyzw)
	{
		const uint32_t query_count = static_cast<uint32_t>(queries_xyzw.size() / 4);
		lgx::Buffer query_buffer(ctx, queries_xyzw.size() * sizeof(float), lgx::BufferType::StorageBuffer);
		lgx::Buffer result_buffer(ctx, query_count * sizeof(float), lgx::BufferType::StorageBuffer);

		const std::string cs_path = std::string(TESTS_SHADER_DIR) + "/Texture3DSample.cs.spv";
		lgx::ComputePipelineInfo pipeline_info{};
		pipeline_info.cs_name = cs_path.c_str();
		const uint32_t constants[3] = { texture.Index(), query_buffer.Index(), result_buffer.Index() };
		pipeline_info.push_constant_size = sizeof(constants);
		lgx::ComputePipeline pipeline(ctx, pipeline_info);

		lgx::CommandBuffer cmd_buf(ctx);
		cmd_buf.ScheduleUpload(queries_xyzw.data(), queries_xyzw.size() * sizeof(float), query_buffer);
		cmd_buf.Barrier(query_buffer, lgx::ResourceUsage::TransferDst, lgx::ResourceUsage::ShaderRead);
		cmd_buf.Barrier(texture, lgx::ResourceUsage::TransferDst, lgx::ResourceUsage::ShaderRead);
		cmd_buf.BindPipeline(pipeline);
		cmd_buf.PushConstants(constants, sizeof(constants));
		cmd_buf.Dispatch(query_count, 1, 1);
		cmd_buf.Barrier(result_buffer, lgx::ResourceUsage::ComputeWrite, lgx::ResourceUsage::TransferSrc);
		lgx::SubmitAndWait(ctx, cmd_buf);

		std::vector<float> results(query_count, 0.0f);
		lgx::Download(ctx, result_buffer, results.data(), results.size() * sizeof(float));
		return results;
	}

	constexpr float snorm_step = 1.0f / 127.0f;
}

TEST(Texture3D, Sampling_InterpolatesBetweenTexelsAndClampsAtTheEdge)
{
	lgx::GraphicsContext ctx("Test context");

	lgx::Texture3DDescription description{};
	description.width = 2;
	description.height = 2;
	description.depth = 2;
	description.format = lgx::TextureFormat::R8Snorm;
	lgx::Texture3D texture(ctx, description);

	/* The texel at (x, y, z) is 16 * (x + 2 y + 4 z) */
	std::vector<int8_t> texels(8);
	for (int8_t i = 0; i < 8; i++)
	{
		texels[i] = static_cast<int8_t>(i * 16);
	}
	lgx::CommandBuffer upload_cmd_buf(ctx);
	upload_cmd_buf.ScheduleUpload(texels.data(), texture, 0);
	lgx::SubmitAndWait(ctx, upload_cmd_buf);

	const std::vector<float> queries = {
		0.25f, 0.25f, 0.25f, 0.0f, /* the middle of the first texel */
		0.75f, 0.75f, 0.75f, 0.0f, /* the middle of the last texel */
		0.50f, 0.50f, 0.50f, 0.0f, /* between all of them */
		0.50f, 0.25f, 0.25f, 0.0f, /* between the first and the second */
		0.00f, 0.00f, 0.00f, 0.0f, /* outside, in front of the first texel */
		1.50f, 1.50f, 1.50f, 0.0f, /* outside, behind the last texel */
	};
	const std::vector<float> results = SampleTexture(ctx, texture, queries);

	constexpr float tolerance = 0.005f;
	EXPECT_NEAR(results[0], 0.0f * snorm_step, tolerance);
	EXPECT_NEAR(results[1], 112.0f * snorm_step, tolerance);
	EXPECT_NEAR(results[2], 56.0f * snorm_step, tolerance);
	EXPECT_NEAR(results[3], 8.0f * snorm_step, tolerance);
	EXPECT_NEAR(results[4], 0.0f * snorm_step, tolerance);
	EXPECT_NEAR(results[5], 112.0f * snorm_step, tolerance);
}

TEST(Texture3D, Sampling_PicksTheMipOfTheLevel)
{
	lgx::GraphicsContext ctx("Test context");

	lgx::Texture3DDescription description{};
	description.width = 4;
	description.height = 4;
	description.depth = 4;
	description.format = lgx::TextureFormat::R8Snorm;
	description.mip_count = 3;
	lgx::Texture3D texture(ctx, description);

	lgx::CommandBuffer upload_cmd_buf(ctx);
	std::vector<std::vector<int8_t>> mips;
	for (uint32_t mip = 0; mip < description.mip_count; mip++)
	{
		const uint32_t side = lgx::CalculateMipSize(description.width, mip);
		mips.emplace_back(side * side * side, static_cast<int8_t>((mip + 1) * 20));
		upload_cmd_buf.ScheduleUpload(mips.back().data(), texture, mip);
	}
	lgx::SubmitAndWait(ctx, upload_cmd_buf);

	const std::vector<float> queries = {
		0.3f, 0.6f, 0.9f, 0.0f,
		0.3f, 0.6f, 0.9f, 1.0f,
		0.3f, 0.6f, 0.9f, 2.0f,
	};
	const std::vector<float> results = SampleTexture(ctx, texture, queries);

	EXPECT_NEAR(results[0], 20.0f * snorm_step, 0.005f);
	EXPECT_NEAR(results[1], 40.0f * snorm_step, 0.005f);
	EXPECT_NEAR(results[2], 60.0f * snorm_step, 0.005f);
}

TEST(Texture3D, SnormStorageWrite_ThenSample_ReadsWhatTheShaderWrote)
{
	lgx::GraphicsContext ctx("Test context");

	lgx::Texture3DDescription description{};
	description.width = 4;
	description.height = 4;
	description.depth = 4;
	description.format = lgx::TextureFormat::R8Snorm;
	description.storage = true;
	lgx::Texture3D texture(ctx, description);

	const std::string cs_path = std::string(TESTS_SHADER_DIR) + "/Texture3DFillSnorm.cs.spv";
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_name = cs_path.c_str();
	pipeline_info.push_constant_size = sizeof(uint32_t);
	lgx::ComputePipeline pipeline(ctx, pipeline_info);

	const uint32_t image_index = texture.StorageIndex(0);
	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.PushConstants(&image_index, sizeof(image_index));
	cmd_buf.Dispatch(1, 1, 1);
	cmd_buf.Barrier(texture, lgx::ResourceUsage::ComputeWrite, lgx::ResourceUsage::TransferSrc);
	lgx::SubmitAndWait(ctx, cmd_buf);

	/* The shader writes -1, -1/3, 1/3 and 1 along x */
	std::vector<int8_t> texels(4 * 4 * 4, 0);
	lgx::Download(ctx, texture, texels.data(), 0);
	const int8_t expected_row[4] = { -127, -42, 42, 127 };
	for (uint32_t i = 0; i < texels.size(); i++)
	{
		EXPECT_EQ(texels[i], expected_row[i % 4]) << "texel " << i;
	}

	const std::vector<float> queries = {
		0.125f, 0.5f, 0.5f, 0.0f,
		0.375f, 0.5f, 0.5f, 0.0f,
		0.625f, 0.5f, 0.5f, 0.0f,
		0.875f, 0.5f, 0.5f, 0.0f,
	};
	const std::vector<float> results = SampleTexture(ctx, texture, queries);
	for (uint32_t i = 0; i < 4; i++)
	{
		EXPECT_NEAR(results[i], static_cast<float>(expected_row[i]) * snorm_step, 0.005f);
	}
}

namespace
{
	std::vector<uint32_t> DownloadWords(lgx::GraphicsContext& ctx, lgx::Buffer& buffer, uint32_t word_count, uint64_t offset = 0)
	{
		std::vector<uint32_t> words(word_count, 0);
		lgx::Download(ctx, buffer, words.data(), words.size() * sizeof(uint32_t), offset);
		return words;
	}

	/* Makes a storage buffer with these words in it, ready to be used by anything */
	lgx::Buffer CreateWordBuffer(lgx::GraphicsContext& ctx, const std::vector<uint32_t>& words)
	{
		lgx::Buffer buffer(ctx, words.size() * sizeof(uint32_t), lgx::BufferType::StorageBuffer);
		lgx::CommandBuffer cmd_buf(ctx);
		cmd_buf.ScheduleUpload(words.data(), words.size() * sizeof(uint32_t), buffer);
		lgx::SubmitAndWait(ctx, cmd_buf);
		return buffer;
	}
}

TEST(Graphics, MaxPushConstantsSize_IsAtLeastWhatVulkanGuarantees)
{
	lgx::GraphicsContext ctx("Test context");

	EXPECT_GE(ctx.MaxPushConstantsSize(), 128u);
}

TEST(Buffer, ScheduleUpload_AtAnOffset_ChangesOnlyThatRange)
{
	lgx::GraphicsContext ctx("Test context");

	lgx::Buffer buffer = CreateWordBuffer(ctx, std::vector<uint32_t>(8, 0));

	const std::vector<uint32_t> part = { 1, 2, 3 };
	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.ScheduleUpload(part.data(), part.size() * sizeof(uint32_t), buffer, 2 * sizeof(uint32_t));
	lgx::SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(DownloadWords(ctx, buffer, 8), (std::vector<uint32_t>{ 0, 0, 1, 2, 3, 0, 0, 0 }));
}

TEST(Buffer, Download_FromAnOffset_ReadsThatRange)
{
	lgx::GraphicsContext ctx("Test context");

	lgx::Buffer buffer = CreateWordBuffer(ctx, { 10, 11, 12, 13, 14, 15 });

	EXPECT_EQ(DownloadWords(ctx, buffer, 3, 2 * sizeof(uint32_t)), (std::vector<uint32_t>{ 12, 13, 14 }));
}

TEST(Buffer, CopyBuffer_WithOffsets_CopiesTheRange)
{
	lgx::GraphicsContext ctx("Test context");

	lgx::Buffer src = CreateWordBuffer(ctx, { 0, 1, 2, 3, 4, 5, 6, 7 });
	lgx::Buffer dst = CreateWordBuffer(ctx, std::vector<uint32_t>(8, 100));

	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.CopyBuffer(src, dst, 3 * sizeof(uint32_t), 2 * sizeof(uint32_t), 4 * sizeof(uint32_t));
	lgx::SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(DownloadWords(ctx, dst, 8), (std::vector<uint32_t>{ 100, 100, 100, 100, 2, 3, 4, 100 }));
	EXPECT_EQ(DownloadWords(ctx, src, 8), (std::vector<uint32_t>{ 0, 1, 2, 3, 4, 5, 6, 7 }));
}

TEST(Buffer, FillBuffer_Range_SetsOnlyThatRange)
{
	lgx::GraphicsContext ctx("Test context");

	lgx::Buffer buffer = CreateWordBuffer(ctx, std::vector<uint32_t>(8, 1));

	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.FillBuffer(buffer, 0xDEADBEEF, 2 * sizeof(uint32_t), 3 * sizeof(uint32_t));
	lgx::SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(DownloadWords(ctx, buffer, 8), (std::vector<uint32_t>{ 1, 1, 0xDEADBEEF, 0xDEADBEEF, 0xDEADBEEF, 1, 1, 1 }));
}

TEST(Buffer, FillBuffer_WholeSize_SetsEverythingFromTheOffset)
{
	lgx::GraphicsContext ctx("Test context");

	lgx::Buffer buffer = CreateWordBuffer(ctx, std::vector<uint32_t>(8, 1));

	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.FillBuffer(buffer, 7, 4 * sizeof(uint32_t));
	lgx::SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(DownloadWords(ctx, buffer, 8), (std::vector<uint32_t>{ 1, 1, 1, 1, 7, 7, 7, 7 }));
}

TEST(Buffer, PushConstants_ChangeBetweenDispatches)
{
	lgx::GraphicsContext ctx("Test context");

	lgx::Buffer results = CreateWordBuffer(ctx, std::vector<uint32_t>(4, 0));

	const std::string cs_path = std::string(TESTS_SHADER_DIR) + "/PushConstants.cs.spv";
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_name = cs_path.c_str();
	pipeline_info.push_constant_size = 3 * sizeof(uint32_t);
	lgx::ComputePipeline pipeline(ctx, pipeline_info);

	/* The shader writes value * 2 at index, in the buffer that is set once for both dispatches */
	const uint32_t results_index = results.Index();
	const uint32_t first[2] = { 0, 10 };
	const uint32_t second[2] = { 3, 21 };
	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.PushConstants(&results_index, sizeof(results_index), 2 * sizeof(uint32_t));
	cmd_buf.PushConstants(first, sizeof(first));
	cmd_buf.Dispatch(1, 1, 1);
	cmd_buf.PushConstants(second, sizeof(second));
	cmd_buf.Dispatch(1, 1, 1);
	cmd_buf.Barrier(results, lgx::ResourceUsage::ComputeWrite, lgx::ResourceUsage::TransferSrc);
	lgx::SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(DownloadWords(ctx, results, 4), (std::vector<uint32_t>{ 20, 0, 0, 42 }));
}

TEST(Shader, CodeInMemory_RunsLikeAFile)
{
	lgx::GraphicsContext ctx("Test context");
	lgx::Buffer results = CreateWordBuffer(ctx, { 0, 0 });
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_code = PushConstants_cs;
	const uint32_t constants[3] = { 1, 21, results.Index() };
	pipeline_info.push_constant_size = sizeof(constants);
	lgx::ComputePipeline pipeline(ctx, pipeline_info);

	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.PushConstants(constants, sizeof(constants));
	cmd_buf.Dispatch(1, 1, 1);
	cmd_buf.Barrier(results, lgx::ResourceUsage::ComputeWrite, lgx::ResourceUsage::TransferSrc);
	lgx::SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(DownloadWords(ctx, results, 2), (std::vector<uint32_t>{ 0, 42 }));
}

int main(int argc, char** argv)
{
	testing::InitGoogleTest(&argc, argv);
	/* Vulkan drivers have threads, which the default style of forking the test does not support */
	GTEST_FLAG_SET(death_test_style, "threadsafe");
	return RUN_ALL_TESTS();
}