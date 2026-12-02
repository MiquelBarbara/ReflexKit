#pragma once

#include "../Reflection.hpp"

#include <string_view>

namespace ReflectionMetadata
{
	REFLECT_METADATA()
	struct Units
	{
		std::string_view symbol;
	};
}
