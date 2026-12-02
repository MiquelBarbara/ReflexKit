#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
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

inline Value enumValue(const EnumNumber& number)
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

template<class T>
constexpr Value::Type fieldValueType()
{
	if constexpr (std::is_same_v<T, bool>)
	{
		return Value::Type::Boolean;
	}
	else if constexpr (std::is_same_v<T, int>)
	{
		return Value::Type::SignedInteger;
	}
	else if constexpr (std::is_same_v<T, unsigned int>)
	{
		return Value::Type::UnsignedInteger;
	}
	else if constexpr (std::is_same_v<T, float>)
	{
		return Value::Type::Real;
	}
	else if constexpr (std::is_enum_v<T>)
	{
		return std::is_signed_v<std::underlying_type_t<T>>
			? Value::Type::SignedInteger : Value::Type::UnsignedInteger;
	}
	else
	{
		static_assert(std::is_same_v<T, std::string>, "Unsupported reflected field type");
		return Value::Type::String;
	}
}

template<class Owner>
struct Field
{
	using OwnerType = Owner;

	const char* name;
	Value::Type valueType;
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
	Value::Type valueType;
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
		field.valueType,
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
	constexpr std::size_t count = std::tuple_size_v<std::remove_cvref_t<decltype(Fields)>>;
	return []<std::size_t... Indices>(std::index_sequence<Indices...>) {
		return std::array<FieldInfo, sizeof...(Indices)>{describeField<Fields, Indices>()...};
	}(std::make_index_sequence<count>{});
}

template<class Owner, auto Member>
constexpr Field<Owner> reflect(const char* name, std::optional<FloatRange> range)
{
	using T = std::remove_cvref_t<decltype(std::declval<Owner&>().*Member)>;
	constexpr std::span<const EnumOption> enumOptions = EnumMetadata<T>::options;
	static_assert(!std::is_enum_v<T> || !enumOptions.empty(), "Marca la declaracion del enum con REFLECT_ENUM()");

	return {
		name,
		fieldValueType<T>(),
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
