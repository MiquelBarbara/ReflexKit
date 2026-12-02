#pragma once

#include "../Reflection.hpp"

#include <stdexcept>

namespace ReflectionMetadata
{
	REFLECT_METADATA()
	struct Range
	{
		float minimum;
		float maximum;

		constexpr void validate() const
		{
			if (!(minimum <= maximum))
			{
				throw std::invalid_argument("Range minimum must not exceed its maximum");
			}
		}
	};
}
