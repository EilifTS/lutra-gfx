#pragma once
#include <inttypes.h>
#include <vector>

using u32 = uint32_t;
using u64 = uint64_t;

namespace lgx
{
	struct MousePosition
	{
		int x{};
		int y{};
	};

	using TextureView = void*;

	/* For the size of a range of a buffer, to take everything from the offset to the end of the buffer */
	constexpr u64 whole_size = ~u64(0);

	enum class PrimitiveTopology
	{
		LineList,
		TriangleList,
	};

	enum class DepthStencilFormat
	{
		D32,
	};

	/* Color formats for render attachments. RenderTargets are always RGBA8, the swapchain format
	   is platform dependent (see GraphicsContext::SwapchainFormat). */
	enum class ColorFormat
	{
		RGBA8,
		BGRA8,
	};

	/* Formats of the texels of a Texture3D. The Snorm and Unorm formats are read and written as floats
	   in shaders, between -1 and 1 and between 0 and 1. */
	enum class TextureFormat
	{
		R8Unorm,
		R8Snorm,
		R32Float,
		RGBA8,
		RGBA32Float,
	};

	/* The size in bytes of one texel of the format, which is also what it takes up in the data
	   that is uploaded to and downloaded from a texture */
	inline u32 TextureFormatSize(TextureFormat format)
	{
		switch (format)
		{
		case TextureFormat::R8Unorm: return 1;
		case TextureFormat::R8Snorm: return 1;
		case TextureFormat::R32Float: return 4;
		case TextureFormat::RGBA8: return 4;
		case TextureFormat::RGBA32Float: return 16;
		}
		return 0;
	}

	enum class SamplerType
	{
		None,
		LinearClamp,
		LinearWrap,
		PointClamp,
		PointWrap
	};

	/* Optional device features an app can ask for when creating a GraphicsContext. They are only
	   enabled if the GPU supports them, so check GraphicsContext::EnabledFeatures() and have a
	   fallback ready. Everything is off by default. */
	struct GraphicsFeatures
	{
		/* Atomic add on 32-bit floats in storage buffers (VK_EXT_shader_atomic_float).
		   Shaders have to use OpAtomicFAddEXT, in HLSL through the vk::ext_instruction attribute,
		   see tests/shaders/FloatAtomicAdd.hlsl. Not available on every platform (e.g. MoltenVK). */
		bool shader_buffer_float_atomic_add{ false };
	};

	/* What a resource was/will be used for, for CommandBuffer::Barrier. Every image in this
	   library stays in VK_IMAGE_LAYOUT_GENERAL permanently, so a barrier here only ever needs
	   to synchronize stage/access - there's no layout tracking to do. */
	enum class ResourceUsage
	{
		ColorAttachment,
		DepthAttachment,
		ShaderRead,
		ComputeWrite,
		ComputeReadWrite,
		TransferSrc,
		TransferDst,

		/* Reads of a uniform buffer, which ShaderRead does not cover */
		UniformRead,
	};

	/* A single descriptor set binding, shared by GraphicsPipelineInfo and ComputePipelineInfo. */
	struct PipelineBinding
	{
		enum class Type
		{
			Sampler,
			SampledImage,
			StorageImage,
			UniformBuffer,
			StorageBuffer,
		};

		enum class Stage
		{
			Vertex,
			Fragment,
			Compute,
		};

		u32 binding_index{};
		Type type{};
		u32 count{};
		Stage stage{};
		SamplerType sampler_type{};
	};

	struct GraphicsPipelineInfo
	{
		const char* vs_name{};
		const char* ps_name{};

		struct DSInfo
		{
			bool depth_enabled{ false };
			DepthStencilFormat ds_format{};
		};
		DSInfo ds_info{};

		PrimitiveTopology topology{ PrimitiveTopology::TriangleList };

		/* Format of the color attachment this pipeline renders to */
		ColorFormat color_format{ ColorFormat::RGBA8 };

		/* Kept as a nested alias so existing code referring to GraphicsPipelineInfo::Binding
		   keeps compiling unchanged. */
		using Binding = PipelineBinding;

		void AddImmutableSampler(u32 binding, SamplerType type, Binding::Stage stage)
		{
			bindings.push_back({ binding, Binding::Type::Sampler, 1, stage, type });
		}
		void AddTexture(u32 binding, Binding::Stage stage)
		{
			bindings.push_back({ binding, Binding::Type::SampledImage, 1, stage, SamplerType::None });
		}
		void AddTextures(u32 binding, u32 count, Binding::Stage stage)
		{
			bindings.push_back({ binding, Binding::Type::SampledImage, count, stage, SamplerType::None });
		}
		void AddStorageImage(u32 binding, Binding::Stage stage)
		{
			bindings.push_back({ binding, Binding::Type::StorageImage, 1, stage, SamplerType::None });
		}
		void AddStorageBuffer(u32 binding, Binding::Stage stage)
		{
			bindings.push_back({ binding, Binding::Type::StorageBuffer, 1, stage, SamplerType::None });
		}
		void AddUniformBuffer(u32 binding, Binding::Stage stage)
		{
			bindings.push_back({ binding, Binding::Type::UniformBuffer, 1, stage, SamplerType::None });
		}

		/* The size in bytes of the push constants of the shaders, which CommandBuffer::PushConstants sets.
		   A multiple of four, at most GraphicsContext::MaxPushConstantsSize(). Both shaders can read them. */
		u32 push_constant_size{};

		/* Leave this empty to have the shaders pick resources by index, see Bindless.hlsli */
		std::vector<Binding> bindings{};
	};

	/* Every binding is implicitly Stage::Compute, so unlike GraphicsPipelineInfo there's no
	   stage parameter to pass. */
	struct ComputePipelineInfo
	{
		const char* cs_name{};

		using Binding = PipelineBinding;

		void AddImmutableSampler(u32 binding, SamplerType type)
		{
			bindings.push_back({ binding, Binding::Type::Sampler, 1, Binding::Stage::Compute, type });
		}
		void AddTexture(u32 binding)
		{
			bindings.push_back({ binding, Binding::Type::SampledImage, 1, Binding::Stage::Compute, SamplerType::None });
		}
		void AddTextures(u32 binding, u32 count)
		{
			bindings.push_back({ binding, Binding::Type::SampledImage, count, Binding::Stage::Compute, SamplerType::None });
		}
		void AddStorageImage(u32 binding)
		{
			bindings.push_back({ binding, Binding::Type::StorageImage, 1, Binding::Stage::Compute, SamplerType::None });
		}
		void AddStorageBuffer(u32 binding)
		{
			bindings.push_back({ binding, Binding::Type::StorageBuffer, 1, Binding::Stage::Compute, SamplerType::None });
		}
		void AddUniformBuffer(u32 binding)
		{
			bindings.push_back({ binding, Binding::Type::UniformBuffer, 1, Binding::Stage::Compute, SamplerType::None });
		}

		/* The size in bytes of the push constants of the shader, which CommandBuffer::PushConstants sets.
		   A multiple of four, at most GraphicsContext::MaxPushConstantsSize(). */
		u32 push_constant_size{};

		/* Leave this empty to have the shaders pick resources by index, see Bindless.hlsli */
		std::vector<Binding> bindings{};
	};
}