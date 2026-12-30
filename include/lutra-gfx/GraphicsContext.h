#pragma once
#include <lutra-gfx/CommonStructs.h>
#include <lutra-gfx/InternalPtr.h>

namespace lgx
{
	class Window;
	class GraphicsContextInternal;

	class GraphicsContext
	{
	public:
		GraphicsContext(const char* app_name);
		GraphicsContext(const char* app_name, const Window& window);
		/* Same as above but also asks for optional features, see GraphicsFeatures. A feature the
		   GPU does not support is left disabled, it does not make the creation fail. */
		GraphicsContext(const char* app_name, const GraphicsFeatures& requested_features);
		GraphicsContext(const char* app_name, const Window& window, const GraphicsFeatures& requested_features);

		void WaitIdle();

		/* Format of the swapchain images, to be used in GraphicsPipelineInfo::color_formats for
		   pipelines rendering to the FrameManager's texture. Only valid for a context created
		   with a window. */
		TextureFormat SwapchainFormat() const;

		/* The optional features that were requested and are supported, and therefore enabled */
		const GraphicsFeatures& EnabledFeatures() const;

		/* The most bytes of push constants a pipeline can have, at least 128 */
		u32 MaxPushConstantsSize() const;

		InternalPtr<GraphicsContextInternal> internal{};
	};
}