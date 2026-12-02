#pragma once

#include "../Reflection.hpp"

#include <string_view>

namespace ReflectionMetadata
{
	REFLECT_METADATA()
	struct AssetFilter
	{
		std::string_view assetType;
	};
}
