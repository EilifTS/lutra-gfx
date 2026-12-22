#include <gtest/gtest.h>
#include <lutra-gfx/Buffer.h>
#include <lutra-gfx/CommandBuffer.h>
#include <lutra-gfx/ComputePipeline.h>
#include <lutra-gfx/GraphicsContext.h>
#include <lutra-gfx/Native.h>
#include <lutra-gfx/RenderTarget.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

TEST(Native, ContextHandles_BelongTogether)
{
	lgx::GraphicsContext ctx("Test context");

	VkQueue queue = VK_NULL_HANDLE;
	vkGetDeviceQueue(lgx::GetVkDevice(ctx), lgx::GetVkQueueFamilyIndex(ctx), 0, &queue);
	EXPECT_EQ(lgx::GetVkQueue(ctx), queue);

	uint32_t device_count = 0;
	ASSERT_EQ(vkEnumeratePhysicalDevices(lgx::GetVkInstance(ctx), &device_count, nullptr), VK_SUCCESS);
	std::vector<VkPhysicalDevice> devices(device_count);
	ASSERT_EQ(vkEnumeratePhysicalDevices(lgx::GetVkInstance(ctx), &device_count, devices.data()), VK_SUCCESS);
	EXPECT_NE(std::find(devices.begin(), devices.end(), lgx::GetVkPhysicalDevice(ctx)), devices.end());
}

TEST(Native, FillingABufferWithVulkan_IsSeenByDownload)
{
	lgx::GraphicsContext ctx("Test context");
	const std::vector<uint32_t> expected(16, 42);
	const uint64_t size = expected.size() * sizeof(uint32_t);
	lgx::Buffer buffer(ctx, size, lgx::BufferType::StorageBuffer);

	lgx::CommandBuffer cmd_buf(ctx);
	vkCmdFillBuffer(lgx::GetVkCommandBuffer(cmd_buf), lgx::GetVkBuffer(buffer), 0, VK_WHOLE_SIZE, 42);
	lgx::SubmitAndWait(ctx, cmd_buf);

	std::vector<uint32_t> result(expected.size());
	lgx::Download(ctx, buffer, result.data(), size);
	EXPECT_EQ(result, expected);
}

TEST(Native, ClearingAnImageWithVulkan_IsSeenByDownload)
{
	lgx::GraphicsContext ctx("Test context");
	const uint32_t side = 4;
	lgx::RenderTarget render_target(ctx, side, side);

	const VkClearColorValue red{ .float32 = { 1.0f, 0.0f, 0.0f, 1.0f } };
	const VkImageSubresourceRange whole_image{ VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
	lgx::CommandBuffer cmd_buf(ctx);
	vkCmdClearColorImage(lgx::GetVkCommandBuffer(cmd_buf), lgx::GetVkImage(render_target), VK_IMAGE_LAYOUT_GENERAL, &red, 1, &whole_image);
	lgx::SubmitAndWait(ctx, cmd_buf);

	const uint32_t red_rgba8 = 0xFF0000FF;
	std::vector<uint32_t> result(side * side);
	lgx::Download(ctx, render_target, result.data());
	EXPECT_EQ(result, std::vector<uint32_t>(side * side, red_rgba8));
}

TEST(Native, PushConstantsSetWithVulkan_AreSeenByDispatch)
{
	lgx::GraphicsContext ctx("Test context");
	const uint64_t size = 4 * sizeof(uint32_t);
	lgx::Buffer results(ctx, size, lgx::BufferType::StorageBuffer);

	const std::string cs_path = std::string(TESTS_SHADER_DIR) + "/PushConstants.cs.spv";
	lgx::ComputePipelineInfo pipeline_info{};
	pipeline_info.cs_name = cs_path.c_str();
	pipeline_info.push_constant_size = 2 * sizeof(uint32_t);
	pipeline_info.AddStorageBuffer(0);
	lgx::ComputePipeline pipeline(ctx, pipeline_info);

	/* The shader writes value * 2 at index */
	const uint32_t index_and_value[2] = { 2, 21 };
	lgx::CommandBuffer cmd_buf(ctx);
	cmd_buf.FillBuffer(results, 0);
	cmd_buf.Barrier(results, lgx::ResourceUsage::TransferDst, lgx::ResourceUsage::ComputeWrite);
	cmd_buf.BindPipeline(pipeline);
	cmd_buf.BindBuffer(results, 0);
	vkCmdPushConstants(lgx::GetVkCommandBuffer(cmd_buf), lgx::GetVkPipelineLayout(pipeline), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(index_and_value), index_and_value);
	cmd_buf.Dispatch(1, 1, 1);
	lgx::SubmitAndWait(ctx, cmd_buf);

	std::vector<uint32_t> result(4);
	lgx::Download(ctx, results, result.data(), size);
	EXPECT_EQ(result, (std::vector<uint32_t>{ 0, 0, 42, 0 }));
}
