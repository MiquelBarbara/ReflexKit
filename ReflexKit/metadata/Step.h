#pragma once

#include "../Reflection.hpp"

#include <stdexcept>

namespace ReflectionMetadata
{
	REFLECT_METADATA()
	struct Step
	{
		float increment;

		constexpr void validate() const
		{
			if (!(increment > 0.0f))
			{
				throw std::invalid_argument("Step must be positive");
			}
		}
	};
}
