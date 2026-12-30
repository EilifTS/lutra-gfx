#pragma once
#include <optional>
#include <vector>

namespace lgx
{
	/* Returns nothing if the file does not exist or could not be read */
	std::optional<std::vector<char>> ReadFile(const char* path);
}
