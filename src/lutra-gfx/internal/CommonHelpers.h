#pragma once
#include <lutra-gfx/CommonStructs.h>
#include <assert.h>
#include "VulkanHPP.h"

namespace lgx
{
	inline vk::Format convert_color_format(ColorFormat format)
	{
		switch (format)
		{
		case ColorFormat::RGBA8: return vk::Format::eR8G8B8A8Unorm;
		case ColorFormat::BGRA8: return vk::Format::eB8G8R8A8Unorm;
		}
		assert(false);
		return vk::Format::eUndefined;
	}

	inline vk::Format convert_texture_format(TextureFormat format)
	{
		switch (format)
		{
		case TextureFormat::R8Unorm: return vk::Format::eR8Unorm;
		case TextureFormat::R8Snorm: return vk::Format::eR8Snorm;
		case TextureFormat::R16Float: return vk::Format::eR16Sfloat;
		case TextureFormat::R32Float: return vk::Format::eR32Sfloat;
		case TextureFormat::RG16Float: return vk::Format::eR16G16Sfloat;
		case TextureFormat::RGBA8: return vk::Format::eR8G8B8A8Unorm;
		case TextureFormat::RGBA8Srgb: return vk::Format::eR8G8B8A8Srgb;
		case TextureFormat::RGBA8Snorm: return vk::Format::eR8G8B8A8Snorm;
		case TextureFormat::RGBA16Float: return vk::Format::eR16G16B16A16Sfloat;
		case TextureFormat::RGBA32Float: return vk::Format::eR32G32B32A32Sfloat;
		}
		assert(false);
		return vk::Format::eUndefined;
	}

	inline vk::Format convert_ds_format(DepthStencilFormat format)
	{
		switch (format)
		{
		case DepthStencilFormat::D32: return vk::Format::eD32Sfloat;
		default: assert(false);
		}
		assert(false);
		return vk::Format::eUndefined;
	}
}