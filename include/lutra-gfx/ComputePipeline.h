#pragma once
#include "GraphicsContext.h"
#include "CommonStructs.h"
#include "InternalPtr.h"

namespace lgx
{
	class ComputePipelineInternal;

	class ComputePipeline
	{
	public:
		ComputePipeline() = default;
		ComputePipeline(GraphicsContext& ctx, const ComputePipelineInfo& info);

		InternalPtr<ComputePipelineInternal> internal{};
	};
}
