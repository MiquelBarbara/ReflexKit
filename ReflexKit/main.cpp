#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include "Value.h"

#define REFLECT_COMPONENT()
constexpr bool validFieldOptions(std::string_view options)
{
	return options.empty()
		|| (options.starts_with("Range(") && options.ends_with(")"));
}

#define REFLECT_FIELD(...)                                               \
    static_assert(validFieldOptions("" #__VA_ARGS__),                    \
                  "Opcion de reflexion desconocida: " #__VA_ARGS__);

REFLECT_COMPONENT()
struct Health
{
	REFLECT_FIELD(Range(0.0f, 100.0f))
	float current = 100.0f;
	REFLECT_FIELD()
	float maximum = 100.0f;
	REFLECT_FIELD()
	bool invulnerable = false;
	REFLECT_FIELD()
	std::string displayName = "Player";
	REFLECT_FIELD()
	int armor = 10;
};

struct FloatRange
{
	float minimum;
	float maximum;
};

struct Field
{
	const char* name;
	Value (*read)(const Health&);
	bool (*write)(Health&, const Value&);
	std::optional<FloatRange> range;
};

template<auto Member>
constexpr Field reflect(const char* name, std::optional<FloatRange> range)
{
	using T = std::remove_cvref_t<decltype(std::declval<Health&>().*Member)>;
	static_assert(std::is_same_v<T, bool> || std::is_same_v<T, float>
		|| std::is_same_v<T, int> || std::is_same_v<T, std::string>);

	return {
		name,
		[](const Health& health) -> Value {
			if constexpr (std::is_same_v<T, bool>)
			{
				return Value::boolean(health.*Member);
			}
			else if constexpr (std::is_same_v<T, float>)
			{
				return Value::real(health.*Member);
			}
			else if constexpr (std::is_same_v<T, int>)
			{
				return Value::signedInteger(health.*Member);
			}
			else
			{
				return Value::string(health.*Member);
			}
		},
		[](Health& health, const Value& value) -> bool {
			if constexpr (std::is_same_v<T, float>)
			{
				const auto* number = value.getIf<double>();
				constexpr double limit = std::numeric_limits<float>::max();
				if (!number || !(*number >= -limit && *number <= limit)) return false;
				health.*Member = static_cast<float>(*number);
			}
			else if constexpr (std::is_same_v<T, int>)
			{
				const auto* integer = value.getIf<std::int64_t>();
				if (!integer || !std::in_range<T>(*integer)) return false;
				health.*Member = static_cast<T>(*integer);
			}
			else
			{
				const auto* typedValue = value.getIf<T>();
				if (!typedValue) return false;
				health.*Member = *typedValue;
			}
			return true;
		},
		range,
	};
}

#include "reflection.generated.h"

int main()
{
	Health health;
	std::cout << std::boolalpha;
	for (const auto& field : fields)
	{
		const Value value = field.read(health);
		std::cout << field.name << ": ";
		if (const auto* number = value.getIf<double>())
		{
			std::cout << *number;
			if (field.range)
			{
				std::cout << " [" << field.range->minimum << ", " << field.range->maximum << ']';
			}
			std::cout << '\n';
		}
		else if (const auto* boolean = value.getIf<bool>())
		{
			std::cout << *boolean << '\n';
			std::cout << "  write(true): " << field.write(health, Value::boolean(true)) << '\n';
			std::cout << "  write(1.0): " << field.write(health, Value::real(1.0)) << '\n';
			std::cout << "  remains true: " << (field.read(health) == Value::boolean(true)) << '\n';
		}
		else if (const auto* text = value.getIf<std::string>())
		{
			std::cout << *text << '\n';
			std::cout << "  write(Boss): " << field.write(health, Value::string("Boss")) << '\n';
			std::cout << "  write(true): " << field.write(health, Value::boolean(true)) << '\n';
			std::cout << "  remains Boss: " << (field.read(health) == Value::string("Boss")) << '\n';
		}
		else if (const auto* integer = value.getIf<std::int64_t>())
		{
			std::cout << *integer << '\n';
			std::cout << "  write(20): " << field.write(health, Value::signedInteger(20)) << '\n';
			std::cout << "  write(true): " << field.write(health, Value::boolean(true)) << '\n';
			std::cout << "  remains 20: " << (field.read(health) == Value::signedInteger(20)) << '\n';
		}
		else
		{
			std::cout << "(unknown type)\n";
		}
	}

	return 0;
}
