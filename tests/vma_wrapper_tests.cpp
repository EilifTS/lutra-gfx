#include <gtest/gtest.h>
#include "internal/GraphicsContextInternal.h"
#include <utility>

namespace
{
	lgx::VMABuffer CreateBuffer(lgx::GraphicsContextInternal& ctx)
	{
		const vk::BufferCreateInfo buffer_info{
			.size = 256,
			.usage = vk::BufferUsageFlagBits::eTransferDst,
		};
		const VmaAllocationCreateInfo allocation_info{ .usage = VMA_MEMORY_USAGE_AUTO };
		return lgx::VMACreateBuffer(ctx.vma_allocator, &buffer_info, &allocation_info, nullptr);
	}

	lgx::VMAImage CreateImage(lgx::GraphicsContextInternal& ctx)
	{
		const vk::ImageCreateInfo image_info{
			.imageType = vk::ImageType::e2D,
			.format = vk::Format::eR8G8B8A8Unorm,
			.extent = { 4, 4, 1 },
			.mipLevels = 1,
			.arrayLayers = 1,
			.usage = vk::ImageUsageFlagBits::eTransferDst,
		};
		const VmaAllocationCreateInfo allocation_info{ .usage = VMA_MEMORY_USAGE_AUTO };
		return lgx::VMACreateImage(ctx.vma_allocator, &image_info, &allocation_info, nullptr);
	}

	uint32_t CountAllocations(const lgx::GraphicsContextInternal& ctx)
	{
		VmaTotalStatistics statistics{};
		vmaCalculateStatistics(ctx.vma_allocator, &statistics);
		return statistics.total.statistics.allocationCount;
	}
}

TEST(VMABuffer, MoveAssign_OverAnotherBuffer_FreesItAndTakesTheHandle)
{
	lgx::GraphicsContextInternal ctx("Test context", lgx::GraphicsFeatures{});
	lgx::VMABuffer buffer = CreateBuffer(ctx);
	lgx::VMABuffer replacement = CreateBuffer(ctx);
	const vk::Buffer replacement_handle = replacement.GetBuffer();

	buffer = std::move(replacement);

	EXPECT_EQ(CountAllocations(ctx), 1u);
	EXPECT_EQ(buffer.GetBuffer(), replacement_handle);
}

TEST(VMAImage, MoveAssign_OverAnotherImage_FreesItAndTakesTheHandle)
{
	lgx::GraphicsContextInternal ctx("Test context", lgx::GraphicsFeatures{});
	lgx::VMAImage image = CreateImage(ctx);
	lgx::VMAImage replacement = CreateImage(ctx);
	const vk::Image replacement_handle = replacement.GetImage();

	image = std::move(replacement);

	EXPECT_EQ(CountAllocations(ctx), 1u);
	EXPECT_EQ(image.GetImage(), replacement_handle);
}
