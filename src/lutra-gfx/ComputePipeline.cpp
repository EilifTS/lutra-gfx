#include <lutra-gfx/ComputePipeline.h>
#include "internal/GraphicsContextInternal.h"
#include "internal/ComputePipelineInternal.h"
#include "internal/MakeInternal.h"

namespace lgx
{
	template struct InternalDeleter<ComputePipelineInternal>;

	ComputePipeline::ComputePipeline(GraphicsContext& ctx, const ComputePipelineInfo& info)
	{
		internal = MakeInternal<ComputePipelineInternal>(*ctx.internal->device, info);
	}
}
