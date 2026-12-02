#pragma once

#include "../Reflection.hpp"

#include <stdexcept>
#include <string_view>

namespace ReflectionMetadata
{
	REFLECT_METADATA()
	struct Id
	{
		std::string_view key;

		constexpr void validate() const
		{
			if (key.empty())
			{
				throw std::invalid_argument("Id must not be empty");
			}
		}
	};

	inline std::string_view persistentFieldId(const FieldInfo& field)
	{
		const auto* id = field.metadata.get<Id>();
		return id ? id->key : field.name;
	}
}
