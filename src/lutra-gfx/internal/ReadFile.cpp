#include "ReadFile.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace lgx
{
	std::optional<std::vector<char>> ReadFile(const char* path)
	{
		std::error_code error{};
		const std::uintmax_t file_size = std::filesystem::file_size(path, error);
		if (error)
		{
			return std::nullopt;
		}

		std::vector<char> data(static_cast<size_t>(file_size));
		std::ifstream file(path, std::ios::binary);
		file.read(data.data(), static_cast<std::streamsize>(data.size()));
		if (!file.good())
		{
			return std::nullopt;
		}

		return data;
	}
}
