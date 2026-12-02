#include <algorithm>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include "Value.h"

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

REFLECT_ENUM()
enum class HealthState : std::uint8_t
{
	Alive = 0,
	KnockedOut = 2,
	Dead = 5,
};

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
	REFLECT_FIELD()
	unsigned int lives = 3;
	REFLECT_FIELD()
	HealthState state = HealthState::Alive;
};

struct FloatRange
{
	float minimum;
	float maximum;
};

template<class T>
using StoredInteger = std::conditional_t<std::is_signed_v<T>, std::int64_t, std::uint64_t>;

using EnumNumber = std::variant<std::int64_t, std::uint64_t>;

struct EnumOption
{
	const char* name;
	EnumNumber number;
};

template<class Enum>
constexpr EnumNumber enumNumber(Enum value)
{
	return static_cast<StoredInteger<std::underlying_type_t<Enum>>>(value);
}

Value enumValue(const EnumNumber& number)
{
	if (const auto* signedNumber = std::get_if<std::int64_t>(&number))
		return Value::signedInteger(*signedNumber);
	return Value::unsignedInteger(std::get<std::uint64_t>(number));
}

template<class T>
struct EnumMetadata
{
	static constexpr std::span<const EnumOption> options{};
};

struct Field
{
	const char* name;
	Value (*read)(const Health&);
	bool (*write)(Health&, const Value&);
	std::optional<FloatRange> range;
	std::span<const EnumOption> enumOptions;
};

template<auto Member>
constexpr Field reflect(const char* name, std::optional<FloatRange> range)
{
	using T = std::remove_cvref_t<decltype(std::declval<Health&>().*Member)>;
	static_assert(std::is_same_v<T, bool> || std::is_same_v<T, float>
		|| std::is_same_v<T, int> || std::is_same_v<T, unsigned int> || std::is_same_v<T, std::string>
		|| std::is_enum_v<T>);
	constexpr std::span<const EnumOption> enumOptions = EnumMetadata<T>::options;
	static_assert(!std::is_enum_v<T> || !enumOptions.empty(), "Marca la declaracion del enum con REFLECT_ENUM()");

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
			else if constexpr (std::is_same_v<T, unsigned int>)
			{
				return Value::unsignedInteger(health.*Member);
			}
			else if constexpr (std::is_enum_v<T>)
			{
				return enumValue(enumNumber(health.*Member));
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
			else if constexpr (std::is_same_v<T, int> || std::is_same_v<T, unsigned int>)
			{
				const auto* integer = value.getIf<StoredInteger<T>>();
				if (!integer || !std::in_range<T>(*integer)) return false;
				health.*Member = static_cast<T>(*integer);
			}
			else if constexpr (std::is_enum_v<T>)
			{
				using Underlying = std::underlying_type_t<T>;
				const auto* integer = value.getIf<StoredInteger<Underlying>>();
				if (!integer) return false;
				const EnumNumber number = *integer;
				if (!std::ranges::any_of(EnumMetadata<T>::options, [&number](const EnumOption& option) {
					return option.number == number;
				})) return false;
				health.*Member = static_cast<T>(static_cast<Underlying>(*integer));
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
		enumOptions,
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
		if (!field.enumOptions.empty())
		{
			std::cout << '\n';
			for (const auto& option : field.enumOptions)
			{
				std::cout << "  " << option.name << " = ";
				std::visit([](auto number) { std::cout << number; }, option.number);
				std::cout << '\n';
			}
			std::cout << "  write(2): " << field.write(health, Value::unsignedInteger(2)) << '\n';
			std::cout << "  write(3): " << field.write(health, Value::unsignedInteger(3)) << '\n';
			const Value selected = field.read(health);
			const auto option = std::ranges::find_if(field.enumOptions, [&selected](const EnumOption& entry) {
				return enumValue(entry.number) == selected;
			});
			if (option != field.enumOptions.end())
				std::cout << "  selected: " << option->name << '\n';
		}
		else if (const auto* number = value.getIf<double>())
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
		else if (const auto* integer = value.getIf<std::uint64_t>())
		{
			std::cout << *integer << '\n';
			std::cout << "  write(5): " << field.write(health, Value::unsignedInteger(5)) << '\n';
			std::cout << "  write(-1): " << field.write(health, Value::signedInteger(-1)) << '\n';
			std::cout << "  write(4294967296): " << field.write(health, Value::unsignedInteger(4'294'967'296ULL)) << '\n';
			std::cout << "  remains 5: " << (field.read(health) == Value::unsignedInteger(5)) << '\n';
		}
		else
		{
			std::cout << "(unknown type)\n";
		}
	}

	return 0;
}
