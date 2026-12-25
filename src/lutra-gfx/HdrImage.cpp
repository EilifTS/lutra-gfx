#include <lutra-gfx/HdrImage.h>
#include "internal/ReadFile.h"
#include <algorithm>
#include <cstring>
#include <memory>
#include <span>

/* Apart from the one of Image.cpp, which then still only loads the other formats */
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_HDR
#define STBI_NO_STDIO
#include <stb_image.h>

namespace lgx
{
	static constexpr int channel_count = 4;

	bool HdrImage::Load(const char* filename)
	{
		const std::optional<std::vector<char>> file_content = ReadFile(filename);
		return file_content && LoadFromMemory(file_content->data(), file_content->size());
	}

	/* stb takes what is missing at the end of a file as black pixels, so this is how to find out that it did */
	struct FileReader
	{
		std::span<const char> unread{};
		bool is_cut_off{ false };
	};

	static int read_bytes(void* user, char* destination, int byte_count)
	{
		FileReader& reader = *static_cast<FileReader*>(user);
		const size_t read_count = std::min(reader.unread.size(), static_cast<size_t>(byte_count));
		if (read_count == 0)
		{
			reader.is_cut_off = true;
			return 0;
		}

		std::memcpy(destination, reader.unread.data(), read_count);
		reader.unread = reader.unread.subspan(read_count);
		return static_cast<int>(read_count);
	}

	/* The number of bytes is never negative, since only other formats go back */
	static void skip_bytes(void* user, int byte_count)
	{
		FileReader& reader = *static_cast<FileReader*>(user);
		reader.unread = reader.unread.subspan(std::min(reader.unread.size(), static_cast<size_t>(byte_count)));
	}

	static int is_at_end(void* user)
	{
		return static_cast<const FileReader*>(user)->unread.empty();
	}

	bool HdrImage::LoadFromMemory(const void* file_content, size_t size)
	{
		FileReader reader{ .unread = { static_cast<const char*>(file_content), size } };
		constexpr stbi_io_callbacks callbacks{ .read = read_bytes, .skip = skip_bytes, .eof = is_at_end };
		int decoded_width = 0;
		int decoded_height = 0;
		int file_channel_count = 0;
		const std::unique_ptr<float, decltype(&stbi_image_free)> decoded(
			stbi_loadf_from_callbacks(&callbacks, &reader, &decoded_width, &decoded_height, &file_channel_count, channel_count),
			stbi_image_free);
		if (decoded == nullptr || reader.is_cut_off)
		{
			return false;
		}

		width = static_cast<u32>(decoded_width);
		height = static_cast<u32>(decoded_height);
		data.assign(decoded.get(), decoded.get() + size_t(channel_count) * width * height);
		return true;
	}
}
