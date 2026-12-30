#pragma once
#include <string>

namespace lgx
{
	/* For failures that neither the library nor its user can recover from. Unlike an assert it also stops release builds. */
	[[noreturn]] void FatalError(const std::string& message);
}
