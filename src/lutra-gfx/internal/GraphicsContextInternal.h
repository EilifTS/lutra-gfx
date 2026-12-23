#pragma once
#include <lutra-gfx/Window.h>
#include "ResourceTable.h"
#include "VulkanHPP.h"
#include <memory>
#include <utility>
#include <vector>

namespace lgx
{
	/* Picks the first device that has all of the extensions, what a ResourceTable needs and a queue family for graphics,
	   which can also present to the surface unless that is null. Stops the program with the reason for each device if there is none. */
	std::pair<vk::PhysicalDevice, u32> select_physical_device_and_queue_family(vk::Instance instance, vk::SurfaceKHR surface, const std::vector<const char*>& required_extensions);

	class GraphicsContextInternal
	{
	public:
		GraphicsContextInternal(const char* app_name, const GraphicsFeatures& requested_features);
		GraphicsContextInternal(const char* app_name, const Window& window, const GraphicsFeatures& requested_features);
		~GraphicsContextInternal();

		void WaitIdle();

		vk::UniqueInstance instance{};
#ifndef NDEBUG /* VL */
		vk::UniqueDebugUtilsMessengerEXT messenger{};
#endif
		vk::PhysicalDevice physical_device{};
		vk::PhysicalDeviceLimits limits{};
		vk::UniqueDevice device{};
		vk::Queue queue{};
		u32 queue_family_index{};

		vk::UniqueSurfaceKHR surface{};
		/* Format the swapchain uses (always sRGB-nonlinear color space). Only meaningful when there is a window. */
		TextureFormat swapchain_color_format{};

		/* The optional features that were requested and are supported by the device */
		GraphicsFeatures enabled_features{};

		VmaAllocator vma_allocator{};

		vk::UniqueCommandPool cmd_pool{};

		std::unique_ptr<ResourceTable> resource_table{};

	private:
		void init(const char* app_name, const Window* window, const GraphicsFeatures& requested_features);
	};
}
