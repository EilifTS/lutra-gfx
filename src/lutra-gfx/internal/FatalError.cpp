#include "FatalError.h"

#include <cstdlib>
#include <iostream>

namespace lgx
{
	void FatalError(const std::string& message)
	{
		std::cerr << "LutraGFX error: " << message << std::endl;
		std::abort();
	}
}
