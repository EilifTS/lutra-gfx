#include <lutra-gfx/Image.h>
#include "internal/ReadFile.h"
#include <spng.h>
#include <fstream>
#include <memory>
#include <utility>

namespace lgx
{
	bool Image::Load(const char* filename)
	{
		const std::optional<std::vector<char>> png_data = ReadFile(filename);
		if (!png_data)
		{
			return false;
		}

		const std::unique_ptr<spng_ctx, decltype(&spng_ctx_free)> ctx(spng_ctx_new(0), spng_ctx_free);
		if (spng_set_png_buffer(ctx.get(), png_data->data(), png_data->size()) != 0)
		{
			return false;
		}

		spng_ihdr image_header{};
		if (spng_get_ihdr(ctx.get(), &image_header) != 0)
		{
			return false;
		}

		size_t decoded_size = 0;
		if (spng_decoded_image_size(ctx.get(), SPNG_FMT_RGBA8, &decoded_size) != 0)
		{
			return false;
		}

		std::vector<char> decoded_data(decoded_size);
		if (spng_decode_image(ctx.get(), decoded_data.data(), decoded_size, SPNG_FMT_RGBA8, SPNG_DECODE_TRNS) != 0)
		{
			return false;
		}

		width = image_header.width;
		height = image_header.height;
		data = std::move(decoded_data);
		return true;
	}

	bool Image::Save(const char* filename) const
	{
		spng_ctx* ctx = spng_ctx_new(SPNG_CTX_ENCODER);
		spng_set_option(ctx, SPNG_ENCODE_TO_BUFFER, 1);

		spng_ihdr image_header{
			.width = width,
			.height = height,
			.bit_depth = 8,
			.color_type = SPNG_COLOR_TYPE_TRUECOLOR_ALPHA,
		};
		spng_set_ihdr(ctx, &image_header);

		bool saved = false;
		if (spng_encode_image(ctx, data.data(), data.size(), SPNG_FMT_PNG, SPNG_ENCODE_FINALIZE) == 0)
		{
			size_t png_size = 0;
			int error = 0;
			void* png_data = spng_get_png_buffer(ctx, &png_size, &error);
			if (error == 0)
			{
				std::ofstream file(filename, std::ios::binary);
				file.write(static_cast<const char*>(png_data), static_cast<std::streamsize>(png_size));
				saved = file.good();
			}
			free(png_data);
		}

		spng_ctx_free(ctx);
		return saved;
	}
}