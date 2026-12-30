#pragma once

#define VK_NO_PROTOTYPES
#define VULKAN_HPP_NO_CONSTRUCTORS
#define VULKAN_HPP_DISPATCH_LOADER_DYNAMIC 1
#define VULKAN_HPP_TYPESAFE_CONVERSION 1
#define VULKAN_HPP_NO_EXCEPTIONS
/* Its own assert would stop debug builds before VkCheck can report what failed */
#define VULKAN_HPP_ASSERT_ON_RESULT(is_success)
#include <vulkan/vulkan.hpp>

#include <volk.h>

#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 0
#include <vk_mem_alloc.h>

#include "FatalError.h"
#include <source_location>
#include <string>
#include <utility>

namespace lgx
{
	/* Stops the program with the result and the place of the call if it is not a success, in release builds too.
	   Only for calls where a non-success result is a programmer-error/fatal condition - calls
	   with an expected alternate outcome (e.g. eErrorOutOfDateKHR) should check vk::Result
	   themselves instead of going through this. */
	inline void VkCheck(vk::Result result, const std::source_location& call = std::source_location::current())
	{
		if (result != vk::Result::eSuccess)
		{
			FatalError("A Vulkan call failed with " + vk::to_string(result) + " at " + call.file_name() + ":" + std::to_string(call.line()) + " in " + call.function_name());
		}
	}

	inline void VkCheck(VkResult result, const std::source_location& call = std::source_location::current())
	{
		VkCheck(static_cast<vk::Result>(result), call);
	}

	/* Unwraps a vulkan.hpp enhanced-mode result (VULKAN_HPP_NO_EXCEPTIONS makes every such call
	   return its result instead of throwing). */
	template <typename T>
	T VkCheck(vk::ResultValue<T> result_value, const std::source_location& call = std::source_location::current())
	{
		VkCheck(result_value.result, call);
		return std::move(result_value.value);
	}

	/* Helpers */
	inline void change_layout(vk::CommandBuffer cmd_buf, vk::Image image, vk::ImageLayout old_layout, vk::ImageLayout new_layout, vk::ImageAspectFlags aspect, uint32_t level_count = 1)
	{
		const vk::ImageSubresourceRange range{
			.aspectMask = aspect,
			.baseMipLevel = 0,
			.levelCount = level_count,
			.baseArrayLayer = 0,
			.layerCount = 1,
		};

		const vk::ImageMemoryBarrier image_barrier{
			.srcAccessMask = vk::AccessFlagBits::eMemoryWrite,
			.dstAccessMask = vk::AccessFlagBits::eMemoryRead | vk::AccessFlagBits::eMemoryWrite,
			.oldLayout = old_layout,
			.newLayout = new_layout,
			.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
			.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
			.image = image,
			.subresourceRange = range,
		};

		cmd_buf.pipelineBarrier(
			vk::PipelineStageFlagBits::eAllCommands,
			vk::PipelineStageFlagBits::eAllCommands,
			vk::DependencyFlagBits::eByRegion,
			{},
			{},
			image_barrier
		);
	}

	/* VMA Wrappers */
	class VMABuffer
	{
	public:
		VMABuffer() {};
		~VMABuffer()
		{
			if (buffer != VK_NULL_HANDLE)
			{
				vmaDestroyBuffer(allocator, buffer, allocation);
			}
		}

		VMABuffer(const VMABuffer&) = delete;
		VMABuffer(VMABuffer&& rhs) noexcept
		{
			allocator = rhs.allocator;
			allocation = rhs.allocation;
			buffer = rhs.buffer;
			rhs.allocator = VK_NULL_HANDLE;
			rhs.allocation = VK_NULL_HANDLE;
			rhs.buffer = VK_NULL_HANDLE;
		}
		VMABuffer& operator=(const VMABuffer&) = delete;
		VMABuffer& operator=(VMABuffer&& rhs) noexcept
		{
			VMABuffer moved(std::move(rhs));
			std::swap(allocator, moved.allocator);
			std::swap(allocation, moved.allocation);
			std::swap(buffer, moved.buffer);
			return *this;
		}

		VmaAllocator GetAllocator() { return allocator; }
		VmaAllocation GetAllocation() { return allocation; }
		vk::Buffer GetBuffer() { return buffer; }

	private:
		VmaAllocator allocator{};
		VmaAllocation allocation{};
		VkBuffer buffer{};

		friend VMABuffer VMACreateBuffer(
			VmaAllocator allocator,
			const vk::BufferCreateInfo* pBufferCreateInfo,
			const VmaAllocationCreateInfo* pAllocationCreateInfo,
			VmaAllocationInfo* pAllocationInfo);
	};

	inline VMABuffer VMACreateBuffer(
		VmaAllocator allocator,
		const vk::BufferCreateInfo* pBufferCreateInfo,
		const VmaAllocationCreateInfo* pAllocationCreateInfo,
		VmaAllocationInfo* pAllocationInfo)
	{
		VMABuffer out_buffer{};
		out_buffer.allocator = allocator;
		const VkBufferCreateInfo vk_buf = *pBufferCreateInfo;
		VkCheck(vmaCreateBuffer(allocator, &vk_buf, pAllocationCreateInfo, &out_buffer.buffer, &out_buffer.allocation, pAllocationInfo));
		return out_buffer;
	}

	class VMAImage
	{
	public:
		VMAImage() {};
		~VMAImage()
		{
			if (image != VK_NULL_HANDLE)
			{
				vmaDestroyImage(allocator, image, allocation);
			}
		}

		VMAImage(const VMAImage&) = delete;
		VMAImage(VMAImage&& rhs) noexcept
		{
			allocator = rhs.allocator;
			allocation = rhs.allocation;
			image = rhs.image;
			rhs.allocator = VK_NULL_HANDLE;
			rhs.allocation = VK_NULL_HANDLE;
			rhs.image = VK_NULL_HANDLE;
		}
		VMAImage& operator=(const VMAImage&) = delete;
		VMAImage& operator=(VMAImage&& rhs) noexcept
		{
			VMAImage moved(std::move(rhs));
			std::swap(allocator, moved.allocator);
			std::swap(allocation, moved.allocation);
			std::swap(image, moved.image);
			return *this;
		}

		VmaAllocator GetAllocator() { return allocator; }
		VmaAllocation GetAllocation() { return allocation; }
		vk::Image GetImage() { return image; }

	private:
		VmaAllocator allocator{};
		VmaAllocation allocation{};
		VkImage image{};

		friend VMAImage VMACreateImage(
			VmaAllocator allocator,
			const vk::ImageCreateInfo* pImageCreateInfo,
			const VmaAllocationCreateInfo* pAllocationCreateInfo,
			VmaAllocationInfo* pAllocationInfo);
	};

	inline VMAImage VMACreateImage(
		VmaAllocator allocator,
		const vk::ImageCreateInfo* pImageCreateInfo,
		const VmaAllocationCreateInfo* pAllocationCreateInfo,
		VmaAllocationInfo* pAllocationInfo)
	{
		VMAImage out_image{};
		out_image.allocator = allocator;
		const VkImageCreateInfo vk_image = *pImageCreateInfo;
		VkCheck(vmaCreateImage(allocator, &vk_image, pAllocationCreateInfo, &out_image.image, &out_image.allocation, pAllocationInfo));
		return out_image;
	}
}
