#pragma once
#include <lutra-gfx/InternalPtr.h>
#include <utility>

namespace lgx
{
	/* Every internal class needs an explicit instantiation of its deleter in the source file of its public class,
	   since users of the library only see the declaration. */
	template <typename T>
	void InternalDeleter<T>::operator()(T* internal) const noexcept
	{
		static_assert(sizeof(T) > 0, "The internal class has to be defined where its deleter is instantiated");
		delete internal;
	}

	template <typename T, typename... Args>
	InternalPtr<T> MakeInternal(Args&&... args)
	{
		return InternalPtr<T>(new T(std::forward<Args>(args)...));
	}
}
