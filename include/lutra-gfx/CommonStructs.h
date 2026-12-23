#pragma once
#include <algorithm>
#include <inttypes.h>
#include <span>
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

	/* The type of the indices in an index buffer */
	enum class IndexFormat
	{
		U16,
		U32,
	};

	/* How a pipeline combines the colors of its pixel shader with what the target already has */
	enum class BlendMode
	{
		/* Replaces it */
		None,

		/* Covers it by the alpha of the shader: color * alpha + target * (1 - alpha) */
		Alpha,

		/* For colors that are already multiplied by their alpha: color + target * (1 - alpha) */
		PremultipliedAlpha,
	};

	/* What a pipeline draws, compared to the depth that is already in the target */
	enum class DepthTest
	{
		NearerOrEqual,

		/* For what is only of interest behind something else, such as the far side of a volume that can have something in it */
		FurtherOrEqual,
	};

	enum class DepthStencilFormat
	{
		D32,
	};

	/* Formats of the texels of a Texture, Texture3D or RenderTarget. The Snorm and Unorm formats are read and written as floats
	   in shaders, between -1 and 1 and between 0 and 1. RGBA8 and BGRA8 are Unorm too. RGBA8Srgb is for colors, such
	   as those of most images, which shaders then read and write as linear values. */
	enum class TextureFormat
	{
		R8Unorm,
		R8Snorm,
		R16Float,
		R32Float,
		RG16Float,
		RGBA8,
		BGRA8,
		RGBA8Srgb,
		RGBA8Snorm,
		RGBA16Float,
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
		case TextureFormat::R16Float: return 2;
		case TextureFormat::R32Float: return 4;
		case TextureFormat::RG16Float: return 4;
		case TextureFormat::RGBA8: return 4;
		case TextureFormat::BGRA8: return 4;
		case TextureFormat::RGBA8Srgb: return 4;
		case TextureFormat::RGBA8Snorm: return 4;
		case TextureFormat::RGBA16Float: return 8;
		case TextureFormat::RGBA32Float: return 16;
		}
		return 0;
	}

	/* The size of a mip level, which is half of the one before it down to one texel */
	inline u32 CalculateMipSize(u32 size, u32 mip)
	{
		const u32 mip_size = size >> mip;
		return mip_size > 0 ? mip_size : 1;
	}

	/* The number of mips it takes to get down to a single texel, for the mip_count of a texture */
	inline u32 CalculateMipCount(u32 width, u32 height, u32 depth = 1)
	{
		u32 mip_count = 1;
		for (u32 largest_side = std::max(width, std::max(height, depth)); largest_side > 1; largest_side >>= 1)
		{
			mip_count++;
		}
		return mip_count;
	}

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

		/* A depth target with DepthTarget::is_read_only, which shaders can read as well */
		DepthRead,
		IndexRead,
		IndirectRead,
		ShaderRead,
		ComputeWrite,
		ComputeReadWrite,
		TransferSrc,
		TransferDst,
	};

	/* One draw of CommandBuffer::DrawIndexedIndirect, as it is laid out in the buffer */
	struct DrawIndexedArguments
	{
		u32 index_count{};
		u32 instance_count{};
		u32 first_index{};

		/* Added to the values from the index buffer, so SV_VertexID includes it */
		int32_t vertex_offset{};

		/* The SV_InstanceID of the first instance */
		u32 first_instance{};
	};
	static_assert(sizeof(DrawIndexedArguments) == 20);

	/* The SPIR-V of a compiled shader, which only has to stay in memory until the pipeline is created */
	using ShaderCode = std::span<const unsigned char>;

	struct GraphicsPipelineInfo
	{
		/* The paths of the compiled shaders */
		const char* vs_name{};
		const char* ps_name{};

		/* Used instead of the path of the same shader when set, for shaders that are built into the program */
		ShaderCode vs_code{};
		ShaderCode ps_code{};

		struct DSInfo
		{
			bool depth_enabled{ false };
			DepthStencilFormat ds_format{};
			DepthTest depth_test{ DepthTest::NearerOrEqual };

			/* Turn it off for something transparent, which is hidden by what is in front of it but hides nothing itself */
			bool depth_write_enabled{ true };

			/* Draws what is outside of the depths from 0 to 1 too, as if it was at the nearest of them. For shadow maps,
			   where something can cast a shadow from behind what the map covers. */
			bool depth_clamp_enabled{ false };
		};
		DSInfo ds_info{};

		PrimitiveTopology topology{ PrimitiveTopology::TriangleList };

		/* Skips the triangles whose vertices go counterclockwise on the screen, like Direct3D does by default */
		bool cull_back_faces{ false };

		/* The same for every color target */
		BlendMode blend_mode{ BlendMode::None };

		/* The formats of the color targets this pipeline renders to, in the order of RenderingDescription::color_targets */
		std::vector<TextureFormat> color_formats{ TextureFormat::RGBA8 };

		/* The size in bytes of the push constants of the shaders, which CommandBuffer::PushConstants sets.
		   A multiple of four, at most GraphicsContext::MaxPushConstantsSize(). Both shaders can read them. */
		u32 push_constant_size{};
	};

	struct ComputePipelineInfo
	{
		/* The path of the compiled shader */
		const char* cs_name{};

		/* Used instead of the path when set, for a shader that is built into the program */
		ShaderCode cs_code{};

		/* The size in bytes of the push constants of the shader, which CommandBuffer::PushConstants sets.
		   A multiple of four, at most GraphicsContext::MaxPushConstantsSize(). */
		u32 push_constant_size{};
	};
}