#pragma once

#include "../Reflection.hpp"

#include <string_view>

namespace ReflectionMetadata
{
	REFLECT_METADATA()
	struct Label
	{
		std::string_view text;
	};
}
