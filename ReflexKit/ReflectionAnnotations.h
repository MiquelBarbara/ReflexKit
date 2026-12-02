#pragma once

#include <string_view>

#define REFLECT_COMPONENT()
#define REFLECT_ENUM()
constexpr bool validFieldOptions(std::string_view options)
{
	return options.empty()
		|| (options.starts_with("Range(") && options.ends_with(")"));
}

#define REFLECT_FIELD(...)                                               \
    static_assert(validFieldOptions("" #__VA_ARGS__),                    \
                  "Opcion de reflexion desconocida: " #__VA_ARGS__);
