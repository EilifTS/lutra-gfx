#pragma once
#include <memory>

namespace lgx
{
	/* Destroys an internal class inside the library, which is the only place its definition is known. This lets
	   the public classes use the destructor and move operations that the compiler generates. */
	template <typename T>
	struct InternalDeleter
	{
		void operator()(T* internal) const noexcept;
	};

	template <typename T>
	using InternalPtr = std::unique_ptr<T, InternalDeleter<T>>;
}
