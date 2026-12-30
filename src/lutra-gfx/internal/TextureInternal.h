#pragma once
#include <lutra-gfx/Texture.h>
#include "MipmappedImage.h"

namespace lgx
{
	class TextureInternal
	{
	public:
		TextureInternal() {};
		TextureInternal(GraphicsContextInternal& ctx, const Image& initial_content);
		TextureInternal(GraphicsContextInternal& ctx, const TextureDescription& description);
		~TextureInternal();

		MipmappedImage image{};

#ifdef USE_IMGUI
		vk::UniqueSampler imgui_sampler{};
		vk::DescriptorSet imgui_set{};
#endif

	private:
		void create_image(GraphicsContextInternal& ctx, vk::CommandBuffer cmd_buf, const TextureDescription& description);
	};
}
