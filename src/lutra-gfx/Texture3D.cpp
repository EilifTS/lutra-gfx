#include <lutra-gfx/Texture3D.h>

#include "internal/Texture3DInternal.h"
#include "internal/MakeInternal.h"

namespace lgx
{
	template struct InternalDeleter<Texture3DInternal>;

	Texture3D::Texture3D(GraphicsContext& ctx, const Texture3DDescription& description)
	{
		internal = MakeInternal<Texture3DInternal>(*ctx.internal, description);
	}

	u32 Texture3D::Width() const { return internal->image.extent.width; }
	u32 Texture3D::Height() const { return internal->image.extent.height; }
	u32 Texture3D::Depth() const { return internal->image.extent.depth; }
	u32 Texture3D::MipCount() const { return internal->image.mip_count; }
	TextureFormat Texture3D::Format() const { return internal->image.format; }

	u32 Texture3D::Index() const
	{
		return internal->image.sampled_slot.Index();
	}

	u32 Texture3D::StorageIndex(u32 mip) const
	{
		assert(mip < internal->image.storage_slots.size());
		return internal->image.storage_slots[mip].Index();
	}
}
