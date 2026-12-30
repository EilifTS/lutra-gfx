#pragma once
#include "MipmappedImage.h"

namespace lgx
{
	class RenderTargetInternal
	{
	public:
		RenderTargetInternal() {};
		RenderTargetInternal(GraphicsContextInternal& ctx, u32 width, u32 height, TextureFormat format);
		~RenderTargetInternal();

		MipmappedImage image{};

#ifdef USE_IMGUI
		vk::UniqueSampler imgui_sampler{};
		vk::DescriptorSet imgui_set{};
#endif
	};
}
