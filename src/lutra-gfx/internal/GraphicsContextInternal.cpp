#include <lutra-gfx/GraphicsContext.h>

#include "GraphicsContextInternal.h"
#include "CommonHelpers.h"
#include <GLFW/glfw3.h>
#include <iostream>
#include <optional>
#include <string>

/* Vulkan HPP boiler plate for setting up a dispatcher */
VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE;

#if ENABLE_PORTABILITY
#include <vulkan/vulkan_beta.h>
#endif

#ifndef NDEBUG /* VL */

VKAPI_ATTR vk::Bool32 VKAPI_CALL debug_utils_messenger_callback(
	vk::DebugUtilsMessageSeverityFlagBitsEXT		message_severity,
	vk::DebugUtilsMessageTypeFlagsEXT				message_type,
	const vk::DebugUtilsMessengerCallbackDataEXT* callback_data,
	void* user_data)
{
	if (message_severity & vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning)
	{
		std::cout << "VL WARNING " << callback_data->messageIdNumber << " " << callback_data->pMessageIdName << ": " << callback_data->pMessage << std::endl;
	}
	else if (message_severity & vk::DebugUtilsMessageSeverityFlagBitsEXT::eError)
	{
		std::cout << "VL ERROR " << callback_data->messageIdNumber << " " << callback_data->pMessageIdName << ": " << callback_data->pMessage << std::endl;
	}
	return VK_FALSE;
}

static vk::DebugUtilsMessengerCreateInfoEXT create_messenger_info()
{
	return vk::DebugUtilsMessengerCreateInfoEXT{
		.messageSeverity = vk::DebugUtilsMessageSeverityFlagBitsEXT::eError | vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning,
		.messageType = vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance,
		.pfnUserCallback = debug_utils_messenger_callback,
	};
}

#endif

namespace lgx
{
	vk::UniqueInstance create_instance(const char* app_name, bool has_window)
	{
		/* Define layers */
		std::vector<const char*> requested_layers{};
#ifndef NDEBUG /* VL */
		requested_layers.push_back("VK_LAYER_KHRONOS_validation");
#endif
		std::vector<vk::LayerProperties> supported_layers = VkCheck(vk::enumerateInstanceLayerProperties());
		std::vector<const char*> layers{};
		for (const char* requested_layer : requested_layers)
		{
			bool found = false;
			for (const vk::LayerProperties& supported_layer : supported_layers)
			{
				if (strcmp(requested_layer, supported_layer.layerName) == 0)
				{
					found = true;
					break;
				}
			}
			if (found)
			{
				std::cout << "Layer enabled: " << requested_layer << std::endl;
				layers.push_back(requested_layer);
			}
			else
			{
				std::cout << "Warning layer not enabled: " << requested_layer << std::endl;
			}
		}

		/* Define instance extensions */
		std::vector<const char*> instance_extensions{};

#ifndef NDEBUG /* VL */
		instance_extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
#endif
#if ENABLE_PORTABILITY
		instance_extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
#endif

		/* Get extensions needed by GLFW */
		if (has_window)
		{
			u32 glwf_instance_extension_count = 0;
			const char** glwf_instance_extension = glfwGetRequiredInstanceExtensions(&glwf_instance_extension_count);
			if (glwf_instance_extension == nullptr)
			{
				/* GLFW found no Vulkan loader (e.g. no Vulkan SDK/MoltenVK installed on macOS). Without
				   its surface extensions no window surface can be created, so fail here with a clear
				   message. */
				FatalError("GLFW could not provide the required Vulkan instance extensions (is a Vulkan loader installed?)");
			}

			for (u32 i = 0; i < glwf_instance_extension_count; i++)
			{
				instance_extensions.push_back(glwf_instance_extension[i]);
			}
		}

#ifndef NDEBUG /* VL */
		const auto messenger_info = create_messenger_info();
#endif

		/* Create instance */
		const vk::ApplicationInfo app_info{
			.pApplicationName = app_name,
			.applicationVersion = 0,
			.pEngineName = "LutraGFX",
			.engineVersion = 0,
			.apiVersion = vk::ApiVersion13,
		};

		const vk::InstanceCreateInfo instance_create_info{
#ifndef NDEBUG /* VL */
			.pNext = &messenger_info,
#endif
#if ENABLE_PORTABILITY
			.flags = vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR,
#endif
			.pApplicationInfo = &app_info,
			.enabledLayerCount = static_cast<u32>(layers.size()),
			.ppEnabledLayerNames = layers.data(),
			.enabledExtensionCount = static_cast<u32>(instance_extensions.size()),
			.ppEnabledExtensionNames = instance_extensions.data(),
		};

		vk::ResultValue<vk::UniqueInstance> instance = vk::createInstanceUnique(instance_create_info);
		if (instance.result == vk::Result::eErrorIncompatibleDriver)
		{
			FatalError("Found no Vulkan driver, is one installed for the GPU?");
		}
		return VkCheck(std::move(instance));
	}

	vk::UniqueSurfaceKHR create_surface(vk::Instance instance, const Window& window)
	{
		GLFWwindow* glfw_window = static_cast<GLFWwindow*>(window.GetHandle());
		VkSurfaceKHR temp_surface = VK_NULL_HANDLE;
		VkCheck(glfwCreateWindowSurface(instance, glfw_window, nullptr, &temp_surface));
		return vk::UniqueSurfaceKHR(temp_surface, instance);
	}

	static TextureFormat select_swapchain_format(vk::PhysicalDevice phys_dev, vk::SurfaceKHR surface)
	{
		/* Only formats exposed through TextureFormat are supported. Prefer RGBA8 (matches most RenderTargets),
		   but some platforms (e.g. MoltenVK) only offer BGRA. */
		std::vector<vk::SurfaceFormatKHR> supported_surface_formats = VkCheck(phys_dev.getSurfaceFormatsKHR(surface));
		for (const TextureFormat preferred : { TextureFormat::RGBA8, TextureFormat::BGRA8 })
		{
			for (const vk::SurfaceFormatKHR& f : supported_surface_formats)
			{
				if (f.format == convert_texture_format(preferred) && f.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear)
				{
					return preferred;
				}
			}
		}
		FatalError("No supported surface format (RGBA8/BGRA8 UNORM) found");
	}

	static std::vector<const char*> get_required_device_extensions(bool has_window)
	{
		std::vector<const char*> required_extensions{};
		required_extensions.push_back(VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME);

		/* The swapchain extension depends on VK_KHR_surface, which the instance only has for a window */
		if (has_window)
		{
			required_extensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
		}

#if ENABLE_PORTABILITY
		required_extensions.push_back(VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME);
#endif

		return required_extensions;
	}

	static bool is_extension_supported(const std::vector<vk::ExtensionProperties>& supported_extensions, const char* extension)
	{
		for (const vk::ExtensionProperties& supported_extension : supported_extensions)
		{
			if (strcmp(extension, supported_extension.extensionName) == 0)
			{
				return true;
			}
		}
		return false;
	}

	/* Returns null if the device supports all of them */
	static const char* find_unsupported_extension(vk::PhysicalDevice pd, const std::vector<const char*>& required_extensions)
	{
		const std::vector<vk::ExtensionProperties> supported_extensions = VkCheck(pd.enumerateDeviceExtensionProperties());
		for (const char* required_extension : required_extensions)
		{
			if (!is_extension_supported(supported_extensions, required_extension))
			{
				return required_extension;
			}
		}
		return nullptr;
	}

	/* Returns null if the device supports everything that DrawIndexedIndirect and the pipelines need */
	static const char* find_missing_drawing_support(vk::PhysicalDevice pd)
	{
		const vk::PhysicalDeviceFeatures features = pd.getFeatures2().features;
		if (!features.multiDrawIndirect)
		{
			return "multiDrawIndirect";
		}
		if (!features.drawIndirectFirstInstance)
		{
			return "drawIndirectFirstInstance";
		}
		if (!features.depthClamp)
		{
			return "depthClamp";
		}
		return nullptr;
	}

	static bool queueFamilyCompatible(vk::PhysicalDevice pd, vk::SurfaceKHR surface, const vk::QueueFamilyProperties props, u32 family_index)
	{
		/* The queue family have to support graphics operations */
		if (!(props.queueFlags & vk::QueueFlagBits::eGraphics)) return false;

		/* If we are not using a window, then no more requirements are needed */
		if (surface == VK_NULL_HANDLE) return true;

		/* Otherwise check for surface support */
		const vk::Bool32 has_surface_support = VkCheck(pd.getSurfaceSupportKHR(family_index, surface));
		if (!has_surface_support) return false;

		return true;
	}

	static std::optional<u32> find_queue_family(vk::PhysicalDevice pd, vk::SurfaceKHR surface)
	{
		const std::vector<vk::QueueFamilyProperties> queue_family_props = pd.getQueueFamilyProperties();
		for (u32 i = 0; i < queue_family_props.size(); i++)
		{
			if (queueFamilyCompatible(pd, surface, queue_family_props[i], i))
			{
				return i;
			}
		}
		return std::nullopt;
	}

	std::pair<vk::PhysicalDevice, u32> select_physical_device_and_queue_family(vk::Instance instance, vk::SurfaceKHR surface, const std::vector<const char*>& required_extensions)
	{
		std::string rejected_devices{};
		for (const vk::PhysicalDevice pd : VkCheck(instance.enumeratePhysicalDevices()))
		{
			const std::string device_name = pd.getProperties().deviceName.data();

			const char* unsupported_extension = find_unsupported_extension(pd, required_extensions);
			if (unsupported_extension != nullptr)
			{
				rejected_devices += "\n  " + device_name + ": does not support " + unsupported_extension;
				continue;
			}

			const char* missing_support = FindMissingResourceTableSupport(pd);
			if (missing_support == nullptr)
			{
				missing_support = find_missing_drawing_support(pd);
			}
			if (missing_support != nullptr)
			{
				rejected_devices += "\n  " + device_name + ": does not support " + missing_support;
				continue;
			}

			const std::optional<u32> queue_family_index = find_queue_family(pd, surface);
			if (!queue_family_index)
			{
				rejected_devices += "\n  " + device_name + ": has no queue for graphics" + (surface ? " that can present to the window" : "");
				continue;
			}

			return { pd, *queue_family_index };
		}

		if (rejected_devices.empty())
		{
			FatalError("Found no GPU that supports Vulkan");
		}
		FatalError("Found no GPU that supports everything that is needed:" + rejected_devices);
	}

	vk::UniqueDevice create_device(vk::PhysicalDevice physical_device, u32 queue_family_index, const std::vector<const char*>& required_extensions, const GraphicsFeatures& requested_features, GraphicsFeatures& enabled_features)
	{
		constexpr float queue_priority = 1.0f;
		vk::DeviceQueueCreateInfo queue_create_info{
			.queueFamilyIndex = queue_family_index,
			.queueCount = 1,
			.pQueuePriorities = &queue_priority,
		};

		/* Optional features, which are only enabled if they are requested and the device supports them */
		const std::vector<vk::ExtensionProperties> supported_extensions = VkCheck(physical_device.enumerateDeviceExtensionProperties());
		std::vector<const char*> device_extensions = required_extensions;
		enabled_features = {};
		vk::PhysicalDeviceShaderAtomicFloatFeaturesEXT atomic_float_features{};
		if (requested_features.shader_buffer_float_atomic_add && is_extension_supported(supported_extensions, VK_EXT_SHADER_ATOMIC_FLOAT_EXTENSION_NAME))
		{
			/* Only ask the device about the feature struct when it knows about the extension */
			vk::PhysicalDeviceShaderAtomicFloatFeaturesEXT supported_atomic_float_features{};
			vk::PhysicalDeviceFeatures2 supported_features{
				.pNext = &supported_atomic_float_features,
			};
			physical_device.getFeatures2(&supported_features);

			if (supported_atomic_float_features.shaderBufferFloat32AtomicAdd)
			{
				atomic_float_features.shaderBufferFloat32AtomicAdd = true;
				device_extensions.push_back(VK_EXT_SHADER_ATOMIC_FLOAT_EXTENSION_NAME);
				enabled_features.shader_buffer_float_atomic_add = true;
			}
		}

		vk::PhysicalDeviceVulkan12Features features12{
			.pNext = enabled_features.shader_buffer_float_atomic_add ? &atomic_float_features : nullptr,
		};

		vk::PhysicalDeviceVulkan13Features features13{
			.pNext = &features12,
			.dynamicRendering = true,
		};

		/* The extended formats let 8 bit and 16 bit formats be storage images, which a Texture3D needs to be written by
		   compute shaders */
		const vk::PhysicalDeviceFeatures supported_core_features = physical_device.getFeatures();
		vk::PhysicalDeviceFeatures2 features2{
			.pNext = &features13,
			.features = {
				.multiDrawIndirect = true,
				.drawIndirectFirstInstance = true,
				.depthClamp = true,
				.samplerAnisotropy = supported_core_features.samplerAnisotropy,
				.shaderStorageImageExtendedFormats = supported_core_features.shaderStorageImageExtendedFormats,
			},
		};

		EnableResourceTableFeatures(features2.features, features12);

		const vk::DeviceCreateInfo device_info{
			.pNext = &features2,
			.queueCreateInfoCount = 1,
			.pQueueCreateInfos = &queue_create_info,
			.enabledExtensionCount = static_cast<u32>(device_extensions.size()),
			.ppEnabledExtensionNames = device_extensions.data(),
		};
		return VkCheck(physical_device.createDeviceUnique(device_info));
	}

	GraphicsContextInternal::GraphicsContextInternal(const char* app_name, const GraphicsFeatures& requested_features)
	{
		init(app_name, nullptr, requested_features);
	}

	GraphicsContextInternal::GraphicsContextInternal(const char* app_name, const Window& window, const GraphicsFeatures& requested_features)
	{
		init(app_name, &window, requested_features);
	}

	GraphicsContextInternal::~GraphicsContextInternal()
	{
		if (device.get() != nullptr)
		{
			VkCheck(device->waitIdle());
		}

		if (vma_allocator != VK_NULL_HANDLE)
		{
			vmaDestroyAllocator(vma_allocator);
		}
	}

	void GraphicsContextInternal::WaitIdle()
	{
		VkCheck(device->waitIdle());
	}

	void GraphicsContextInternal::init(const char* app_name, const Window* window, const GraphicsFeatures& requested_features)
	{
		/* Load the Vulkan loader once through volk, and share it with the vulkan.hpp dispatcher
		   so both always talk to the same loader. */
		if (volkInitialize() != VK_SUCCESS)
		{
			FatalError("Failed to load the Vulkan loader");
		}

		/* First initialize step of the dispatcher */
		VULKAN_HPP_DEFAULT_DISPATCHER.init(vkGetInstanceProcAddr);

		const bool has_window = window != nullptr;

		/* Create instance */
		instance = create_instance(app_name, has_window);

		/* Second initialize step of the dispatcher */
		VULKAN_HPP_DEFAULT_DISPATCHER.init(*instance);

		volkLoadInstance(*instance);

#ifndef NDEBUG /* VL */
		messenger = VkCheck(instance->createDebugUtilsMessengerEXTUnique(create_messenger_info()));
#endif

		/* Create surface */
		if (has_window)
		{
			surface = create_surface(*instance, *window);
		}

		/* Get physical device */
		const std::vector<const char*> required_extensions = get_required_device_extensions(has_window);
		std::tie(physical_device, queue_family_index) = select_physical_device_and_queue_family(instance.get(), *surface /* Surface is null handle when there is no window */, required_extensions);

		limits = physical_device.getProperties().limits;

		if (has_window)
		{
			swapchain_color_format = select_swapchain_format(physical_device, *surface);
		}

		/* Create the logical device */
		device = create_device(physical_device, queue_family_index, required_extensions, requested_features, enabled_features);

		/* Third initialize step of the dispatcher */
		VULKAN_HPP_DEFAULT_DISPATCHER.init(*device);

		/* Load device-level entry points directly from the driver (skips loader trampolines) */
		volkLoadDevice(*device);

		/* Get the device queue */
		queue = device->getQueue(queue_family_index, 0);

		/* Create the Vulkan Memory Allocator */
		VmaAllocatorCreateInfo vma_info{};
		vma_info.instance = *instance;
		vma_info.physicalDevice = physical_device;
		vma_info.device = *device;
		vma_info.vulkanApiVersion = vk::ApiVersion13;

		VmaVulkanFunctions vma_vk_functions{};
		vmaImportVulkanFunctionsFromVolk(&vma_info, &vma_vk_functions);
		vma_info.pVulkanFunctions = &vma_vk_functions;
		
		VkCheck(vmaCreateAllocator(&vma_info, &vma_allocator));

		/* Create the command pool */
		const vk::CommandPoolCreateInfo pool_info{
			.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
			.queueFamilyIndex = queue_family_index,
		};
		cmd_pool = VkCheck(device->createCommandPoolUnique(pool_info));

		const float max_anisotropy = physical_device.getFeatures().samplerAnisotropy ? limits.maxSamplerAnisotropy : 1.0f;
		resource_table = std::make_unique<ResourceTable>(*device, limits.maxStorageBufferRange, max_anisotropy);
	}
}