#include "Texture3DInternal.h"
#include "CommandBufferInternal.h"

namespace lgx
{
	Texture3DInternal::Texture3DInternal(GraphicsContextInternal& ctx, const Texture3DDescription& description)
	{
		CommandBufferInternal cmd_buf(ctx);
		image = MipmappedImage(ctx, *cmd_buf.cmd_buf, {
			.type = vk::ImageType::e3D,
			.extent = { description.width, description.height, description.depth },
			.format = description.format,
			.mip_count = description.mip_count,
			.storage = description.storage,
		});
		SubmitAndWaitInternal(ctx, cmd_buf);
	}
}
