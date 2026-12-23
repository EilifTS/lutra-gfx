#include <lutra-gfx/Image.h>
#include "internal/ReadFile.h"
#include <fstream>
#include <limits>
#include <memory>

/* Static, so that it does not clash with the stb of a project that uses this library */
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include <stb_image.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>

namespace lgx
{
	static constexpr int channel_count = 4;

	bool Image::Load(const char* filename)
	{
		const std::optional<std::vector<char>> file_content = ReadFile(filename);
		return file_content && LoadFromMemory(file_content->data(), file_content->size());
	}

	bool Image::LoadFromMemory(const void* file_content, size_t size)
	{
		if (size > static_cast<size_t>(std::numeric_limits<int>::max()))
		{
			return false;
		}

		int decoded_width = 0;
		int decoded_height = 0;
		int file_channel_count = 0;
		const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> decoded(
			stbi_load_from_memory(static_cast<const stbi_uc*>(file_content), static_cast<int>(size), &decoded_width, &decoded_height, &file_channel_count, channel_count),
			stbi_image_free);
		if (decoded == nullptr)
		{
			return false;
		}

		width = static_cast<u32>(decoded_width);
		height = static_cast<u32>(decoded_height);
		data.assign(decoded.get(), decoded.get() + size_t(channel_count) * width * height);
		return true;
	}

	static void write_to_file(void* file, void* png, int size)
	{
		static_cast<std::ofstream*>(file)->write(static_cast<const char*>(png), size);
	}

	bool Image::Save(const char* filename) const
	{
		if (data.empty())
		{
			return false;
		}

		std::ofstream file(filename, std::ios::binary);
		const int stride = channel_count * static_cast<int>(width);
		const bool encoded = stbi_write_png_to_func(write_to_file, &file, static_cast<int>(width), static_cast<int>(height), channel_count, data.data(), stride) != 0;
		file.close();
		return encoded && file.good();
	}
}
