#pragma once

#include <type_traits>


namespace augment
{

	template<typename T, typename U>
	T implicit_cast(U u)
	{
		return u;
	}

} // namespace augment

#include "auto_ptr.hpp"
#include "auto_array.hpp"

// 注：IUnknownImplementation.hpp 已删除（随 UPnPFinder tier 1/2 COM 方案废弃）
