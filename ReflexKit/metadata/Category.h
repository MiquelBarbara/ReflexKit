#pragma once

#include "../Reflection.hpp"

#include <string_view>

namespace ReflectionMetadata
{
	REFLECT_METADATA()
	struct Category
	{
		std::string_view name;
	};
}
