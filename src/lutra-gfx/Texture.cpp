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

	Texture::Texture(GraphicsContext& ctx, const TextureDescription& description)
	{
		internal = MakeInternal<TextureInternal>(*ctx.internal, description);
	}

	u32 Texture::Width() const { return internal->image.extent.width; }
	u32 Texture::Height() const { return internal->image.extent.height; }
	u32 Texture::MipCount() const { return internal->image.mip_count; }
	TextureFormat Texture::Format() const { return internal->image.format; }

	u32 Texture::Index() const
	{
		return internal->image.sampled_slot.Index();
	}

	u32 Texture::StorageIndex(u32 mip) const
	{
		assert(mip < internal->image.storage_slots.size());
		return internal->image.storage_slots[mip].Index();
	}

#ifdef USE_IMGUI
	void* Texture::GetImGuiID() const {
		return static_cast<void*>(internal->imgui_set);
	}
#endif
}