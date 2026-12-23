#include "Texture3DInternal.h"
#include "CommandBufferInternal.h"

namespace lgx
{
	Texture3DInternal::Texture3DInternal(GraphicsContextInternal& ctx, const Texture3DInfo& info)
	{
		CommandBufferInternal cmd_buf(ctx);
		image = MipmappedImage(ctx, *cmd_buf.cmd_buf, {
			.type = vk::ImageType::e3D,
			.extent = { info.width, info.height, info.depth },
			.format = info.format,
			.mip_count = info.mip_count,
			.storage = info.storage,
		});
		SubmitAndWaitInternal(ctx, cmd_buf);
	}
}
