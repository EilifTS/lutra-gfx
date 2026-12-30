#pragma once
#include <lutra-gfx/Texture3D.h>
#include "MipmappedImage.h"

namespace lgx
{
	class Texture3DInternal
	{
	public:
		Texture3DInternal() {};
		Texture3DInternal(GraphicsContextInternal& ctx, const Texture3DDescription& description);

		MipmappedImage image{};
	};
}
