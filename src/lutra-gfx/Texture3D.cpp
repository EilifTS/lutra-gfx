#include <lutra-gfx/Texture3D.h>

#include "internal/Texture3DInternal.h"
#include "internal/MakeInternal.h"

namespace lgx
{
	template struct InternalDeleter<Texture3DInternal>;

	Texture3D::Texture3D(GraphicsContext& ctx, const Texture3DInfo& info)
	{
		internal = MakeInternal<Texture3DInternal>(*ctx.internal, info);
	}

	u32 Texture3D::Width() const { return internal->width; }
	u32 Texture3D::Height() const { return internal->height; }
	u32 Texture3D::Depth() const { return internal->depth; }
	u32 Texture3D::MipCount() const { return internal->mip_count; }
	TextureFormat Texture3D::Format() const { return internal->texture_format; }

	TextureView Texture3D::DefaultView() const
	{
		return *internal->view;
	}

	TextureView Texture3D::MipView(u32 mip) const
	{
		assert(mip < internal->mip_count);
		return *internal->mip_views[mip];
	}
}
