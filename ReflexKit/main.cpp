#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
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

REFLECT_COMPONENT()
struct Movement
{
	REFLECT_FIELD(Range(0.0f, 20.0f))
	float speed = 5.0f;

	REFLECT_FIELD()
	bool grounded = true;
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

template<class Owner>
struct Field
{
	using OwnerType = Owner;

	const char* name;
	Value (*read)(const Owner&);
	bool (*write)(Owner&, const Value&);
	std::optional<FloatRange> range;
	std::span<const EnumOption> enumOptions;
};

// Borrowed reference. The component must outlive the reference and its use.
class ComponentRef
{
public:
	template<class Owner>
	static ComponentRef from(Owner& owner)
	{
		return ComponentRef(std::addressof(owner), typeid(Owner));
	}

	template<class Owner>
	Owner* get() const
	{
		return *m_type == typeid(Owner) ? static_cast<Owner*>(m_object) : nullptr;
	}

private:
	ComponentRef(void* object, const std::type_info& type)
		: m_object(object), m_type(&type)
	{
	}

	void* m_object;
	const std::type_info* m_type;
};

struct FieldInfo
{
	std::string_view name;
	std::optional<FloatRange> range;
	std::span<const EnumOption> enumOptions;
	std::optional<Value> (*read)(ComponentRef);
	bool (*write)(ComponentRef, const Value&);
};

struct ComponentDescriptor
{
	std::string_view name;
	std::span<const FieldInfo> fields;
};

template<auto& Fields, std::size_t Index>
constexpr FieldInfo describeField()
{
	const auto& field = Fields[Index];
	using Owner = typename std::remove_cvref_t<decltype(field)>::OwnerType;
	return {
		field.name,
		field.range,
		field.enumOptions,
		[](ComponentRef object) -> std::optional<Value> {
			const auto* owner = object.get<Owner>();
			if (!owner) return std::nullopt;
			return Fields[Index].read(*owner);
		},
		[](ComponentRef object, const Value& value) {
			auto* owner = object.get<Owner>();
			return owner && Fields[Index].write(*owner, value);
		},
	};
}

template<auto& Fields>
constexpr auto describeFields()
{
	constexpr std::size_t count = std::extent_v<std::remove_reference_t<decltype(Fields)>>;
	return []<std::size_t... Indices>(std::index_sequence<Indices...>) {
		return std::array<FieldInfo, sizeof...(Indices)>{describeField<Fields, Indices>()...};
	}(std::make_index_sequence<count>{});
}

template<class Owner, auto Member>
constexpr Field<Owner> reflect(const char* name, std::optional<FloatRange> range)
{
	using T = std::remove_cvref_t<decltype(std::declval<Owner&>().*Member)>;
	static_assert(std::is_same_v<T, bool> || std::is_same_v<T, float>
		|| std::is_same_v<T, int> || std::is_same_v<T, unsigned int> || std::is_same_v<T, std::string>
		|| std::is_enum_v<T>);
	constexpr std::span<const EnumOption> enumOptions = EnumMetadata<T>::options;
	static_assert(!std::is_enum_v<T> || !enumOptions.empty(), "Marca la declaracion del enum con REFLECT_ENUM()");

	return {
		name,
		[](const Owner& owner) -> Value {
			if constexpr (std::is_same_v<T, bool>)
			{
				return Value::boolean(owner.*Member);
			}
			else if constexpr (std::is_same_v<T, float>)
			{
				return Value::real(owner.*Member);
			}
			else if constexpr (std::is_same_v<T, int>)
			{
				return Value::signedInteger(owner.*Member);
			}
			else if constexpr (std::is_same_v<T, unsigned int>)
			{
				return Value::unsignedInteger(owner.*Member);
			}
			else if constexpr (std::is_enum_v<T>)
			{
				return enumValue(enumNumber(owner.*Member));
			}
			else
			{
				return Value::string(owner.*Member);
			}
		},
		[](Owner& owner, const Value& value) -> bool {
			if constexpr (std::is_same_v<T, float>)
			{
				const auto* number = value.getIf<double>();
				constexpr double limit = std::numeric_limits<float>::max();
				if (!number || !(*number >= -limit && *number <= limit)) return false;
				owner.*Member = static_cast<float>(*number);
			}
			else if constexpr (std::is_same_v<T, int> || std::is_same_v<T, unsigned int>)
			{
				const auto* integer = value.getIf<StoredInteger<T>>();
				if (!integer || !std::in_range<T>(*integer)) return false;
				owner.*Member = static_cast<T>(*integer);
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
				owner.*Member = static_cast<T>(static_cast<Underlying>(*integer));
			}
			else
			{
				const auto* typedValue = value.getIf<T>();
				if (!typedValue) return false;
				owner.*Member = *typedValue;
			}
			return true;
		},
		range,
		enumOptions,
	};
}

#include "reflection.generated.h"

constexpr const ComponentDescriptor* findComponent(std::string_view name)
{
	const auto descriptor = std::ranges::find(componentDescriptors, name, &ComponentDescriptor::name);
	return descriptor == componentDescriptors.end() ? nullptr : &*descriptor;
}

int main()
{
	Health health;
	std::cout << std::boolalpha;
	for (const auto& field : HealthFields)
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

	const auto* component = findComponent("Movement");
	if (!component)
	{
		std::cerr << "Movement is missing from the registry\n";
		return 1;
	}

	std::cout << "\nComponent registry\n";
	std::cout << component->name << '\n';
	for (const auto& field : component->fields)
	{
		std::cout << "  " << field.name;
		if (field.range)
			std::cout << " [" << field.range->minimum << ", " << field.range->maximum << ']';
		std::cout << '\n';
	}
	std::cout << "Missing: " << (findComponent("Missing") == nullptr ? "not found" : "found") << '\n';

	const auto speed = std::ranges::find(component->fields, "speed", &FieldInfo::name);
	if (speed == component->fields.end())
	{
		std::cerr << "Movement.speed is missing from the registry\n";
		return 1;
	}

	Movement movement{};
	const auto movementRef = ComponentRef::from(movement);
	const auto healthRef = ComponentRef::from(health);
	const auto before = speed->read(movementRef);
	const bool wroteSpeed = speed->write(movementRef, Value::real(8.0));
	const auto after = speed->read(movementRef);
	const bool rejectedHealthRead = !speed->read(healthRef);
	const bool rejectedHealthWrite = !speed->write(healthRef, Value::real(12.0));

	const auto* initialSpeed = before ? before->getIf<double>() : nullptr;
	const auto* updatedSpeed = after ? after->getIf<double>() : nullptr;
	if (initialSpeed && updatedSpeed)
		std::cout << "Movement.speed: " << *initialSpeed << " -> " << *updatedSpeed << '\n';
	std::cout << "Rejected Health read: " << rejectedHealthRead << '\n';
	std::cout << "Rejected Health write: " << rejectedHealthWrite << '\n';

	return initialSpeed && *initialSpeed == 5.0 && wroteSpeed && updatedSpeed && *updatedSpeed == 8.0
		&& rejectedHealthRead && rejectedHealthWrite ? 0 : 1;
}
