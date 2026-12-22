#include <lutra-gfx/Texture.h>

#include "internal/TextureInternal.h"
#include "internal/MakeInternal.h"

namespace lgx
{
	template struct InternalDeleter<TextureInternal>;

	Texture::Texture(GraphicsContext& ctx, const Image& image)
	{
		internal = MakeInternal<TextureInternal>(*ctx.internal, image);
	}

	u32 Texture::Width() const {
		return internal->width;
	}

	u32 Texture::Height() const {
		return internal->height;
	}

	u32 Texture::Index() const {
		return internal->sampled_slot.Index();
	}

	TextureView Texture::DefaultView() const {
		return *internal->view;
	}

#ifdef USE_IMGUI
	void* Texture::GetImGuiID() const {
		return static_cast<void*>(internal->imgui_set);
	}
#endif
}