#pragma once
#include <vector>
#include "GraphicsContext.h"
#include "CommonStructs.h"
#include "InternalPtr.h"

namespace lgx
{
	class GraphicsPipelineInternal;

	class GraphicsPipeline
	{
	public:
		GraphicsPipeline() = default;
		GraphicsPipeline(GraphicsContext& ctx, const GraphicsPipelineInfo& info);

		InternalPtr<GraphicsPipelineInternal> internal{};
	};
}