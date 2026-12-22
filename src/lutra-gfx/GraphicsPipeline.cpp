#include <lutra-gfx/GraphicsPipeline.h>
#include "internal/GraphicsContextInternal.h"
#include "internal/GraphicsPipelineInternal.h"
#include "internal/MakeInternal.h"

namespace lgx
{
	template struct InternalDeleter<GraphicsPipelineInternal>;

	GraphicsPipeline::GraphicsPipeline(GraphicsContext& ctx, const GraphicsPipelineInfo& info)
	{
		internal = MakeInternal<GraphicsPipelineInternal>(*ctx.internal->device, info);
	}
}