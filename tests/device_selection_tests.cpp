#include <gtest/gtest.h>
#include "internal/GraphicsContextInternal.h"
#include <cstdint>
#include <vector>

namespace
{
	/* A device without any extensions or features, that only exists for the functions below */
	const VkPhysicalDevice unsuitable_device = reinterpret_cast<VkPhysicalDevice>(static_cast<uintptr_t>(1));

	vk::detail::DispatchLoaderDynamic original_functions{};
	VkPhysicalDevice suitable_device = VK_NULL_HANDLE;

	VKAPI_ATTR VkResult VKAPI_CALL EnumerateUnsuitableDeviceFirst(VkInstance, uint32_t* count, VkPhysicalDevice* devices)
	{
		*count = 2;
		if (devices != nullptr)
		{
			devices[0] = unsuitable_device;
			devices[1] = suitable_device;
		}
		return VK_SUCCESS;
	}

	VKAPI_ATTR void VKAPI_CALL GetProperties(VkPhysicalDevice device, VkPhysicalDeviceProperties* properties)
	{
		if (device == unsuitable_device)
		{
			*properties = {};
			return;
		}
		original_functions.vkGetPhysicalDeviceProperties(device, properties);
	}

	VKAPI_ATTR VkResult VKAPI_CALL EnumerateExtensions(VkPhysicalDevice device, const char* layer, uint32_t* count, VkExtensionProperties* extensions)
	{
		if (device == unsuitable_device)
		{
			*count = 0;
			return VK_SUCCESS;
		}
		return original_functions.vkEnumerateDeviceExtensionProperties(device, layer, count, extensions);
	}

	VKAPI_ATTR void VKAPI_CALL GetFeatures(VkPhysicalDevice device, VkPhysicalDeviceFeatures2* features)
	{
		if (device == unsuitable_device)
		{
			return;
		}
		original_functions.vkGetPhysicalDeviceFeatures2(device, features);
	}

	/* Puts an unsuitable device in front of the one that the context uses, for as long as this exists */
	class UnsuitableDeviceScope
	{
	public:
		explicit UnsuitableDeviceScope(const lgx::GraphicsContextInternal& ctx)
		{
			original_functions = VULKAN_HPP_DEFAULT_DISPATCHER;
			suitable_device = ctx.physical_device;
			VULKAN_HPP_DEFAULT_DISPATCHER.vkEnumeratePhysicalDevices = EnumerateUnsuitableDeviceFirst;
			VULKAN_HPP_DEFAULT_DISPATCHER.vkGetPhysicalDeviceProperties = GetProperties;
			VULKAN_HPP_DEFAULT_DISPATCHER.vkEnumerateDeviceExtensionProperties = EnumerateExtensions;
			VULKAN_HPP_DEFAULT_DISPATCHER.vkGetPhysicalDeviceFeatures2 = GetFeatures;
		}

		~UnsuitableDeviceScope()
		{
			VULKAN_HPP_DEFAULT_DISPATCHER = original_functions;
		}

		UnsuitableDeviceScope(const UnsuitableDeviceScope&) = delete;
		UnsuitableDeviceScope& operator=(const UnsuitableDeviceScope&) = delete;
	};
}

TEST(DeviceSelection, FirstDeviceIsMissingAnExtension_PicksTheNextOne)
{
	lgx::GraphicsContextInternal ctx("Test context", lgx::GraphicsFeatures{});
	const UnsuitableDeviceScope unsuitable_device_scope(ctx);

	const auto [device, queue_family_index] = lgx::select_physical_device_and_queue_family(*ctx.instance, VK_NULL_HANDLE, { VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME });

	EXPECT_EQ(device, ctx.physical_device);
	EXPECT_EQ(queue_family_index, ctx.queue_family_index);
}

TEST(DeviceSelection, FirstDeviceIsMissingAFeature_PicksTheNextOne)
{
	lgx::GraphicsContextInternal ctx("Test context", lgx::GraphicsFeatures{});
	const UnsuitableDeviceScope unsuitable_device_scope(ctx);

	const auto [device, queue_family_index] = lgx::select_physical_device_and_queue_family(*ctx.instance, VK_NULL_HANDLE, {});

	EXPECT_NE(lgx::FindMissingResourceTableSupport(unsuitable_device), nullptr);
	EXPECT_EQ(device, ctx.physical_device);
	EXPECT_EQ(queue_family_index, ctx.queue_family_index);
}

TEST(DeviceSelectionDeathTest, NoDeviceHasTheExtension_ReportsIt)
{
	lgx::GraphicsContextInternal ctx("Test context", lgx::GraphicsFeatures{});

	EXPECT_DEATH(lgx::select_physical_device_and_queue_family(*ctx.instance, VK_NULL_HANDLE, { "VK_LGX_missing" }), "does not support VK_LGX_missing");
}
