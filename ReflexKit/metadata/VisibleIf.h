#pragma once

#include "../Reflection.hpp"

#include <string_view>

namespace ReflectionMetadata
{
	REFLECT_METADATA()
	struct VisibleIf
	{
		std::string_view fieldName;
		std::string_view enumOption;
	};
}
