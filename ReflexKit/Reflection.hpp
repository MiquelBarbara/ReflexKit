#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <variant>
#include <vector>

#include "ReflectionMetadata.generated.hpp"
#include "Value.h"

#define REFLECT_TYPE()
#define REFLECT_ENUM()
#define REFLECT_METADATA()

constexpr bool validFieldOptions(std::string_view options)
{
	const auto& names = reflection_detail::metadataNames;
	const auto trim = [](std::string_view text) {
		const auto first = text.find_first_not_of(' ');
		return first == std::string_view::npos
			? std::string_view{} : text.substr(first, text.find_last_not_of(' ') - first + 1);
	};

	options = trim(options);
	while (!options.empty())
	{
		const auto firstParen = options.find('(');
		if (firstParen == std::string_view::npos
			|| std::ranges::find(names, trim(options.substr(0, firstParen))) == names.end())
		{
			return false;
		}

		std::size_t depth = 1;
		bool quoted = false;
		std::size_t index = firstParen + 1;
		for (; index < options.size() && depth != 0; ++index)
		{
			const char character = options[index];
			if (quoted && character == '\\' && index + 1 < options.size())
			{
				++index;
			}
			else if (character == '"')
			{
				quoted = !quoted;
			}
			else if (!quoted && character == '(')
			{
				++depth;
			}
			else if (!quoted && character == ')')
			{
				--depth;
			}
		}
		if (depth != 0)
		{
			return false;
		}

		options = trim(options.substr(index));
		if (options.empty())
		{
			return true;
		}
		if (options.front() != ',')
		{
			return false;
		}
		options = trim(options.substr(1));
		if (options.empty())
		{
			return false;
		}
	}
	return true;
}

#define REFLECT_FIELD(...)                                             \
    static_assert(validFieldOptions("" #__VA_ARGS__),                   \
                  "Opcion de reflexion desconocida: " #__VA_ARGS__);

class FieldMetadata
{
public:
	constexpr FieldMetadata() = default;

	template<auto& Values>
	static constexpr FieldMetadata from()
	{
		return FieldMetadata(entries<Values>);
	}

	template<class Option>
	const Option* get() const noexcept
	{
		for (const auto& entry : m_entries)
		{
			if (*entry.type == typeid(Option))
			{
				return static_cast<const Option*>(entry.value);
			}
		}
		return nullptr;
	}

private:
	struct Entry
	{
		const std::type_info* type;
		const void* value;
	};

	explicit constexpr FieldMetadata(std::span<const Entry> entries) : m_entries(entries)
	{
	}

	template<auto& Values>
	static constexpr auto entries = []<std::size_t... Indices>(std::index_sequence<Indices...>) {
		using Tuple = std::remove_cvref_t<decltype(Values)>;
		return std::array<Entry, sizeof...(Indices)>{
			Entry{&typeid(std::tuple_element_t<Indices, Tuple>), std::addressof(std::get<Indices>(Values))}...,
		};
	}(std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<decltype(Values)>>>{});

	std::span<const Entry> m_entries;
};

template<class T, class... Options>
inline constexpr bool uniqueMetadataType = (0 + ... + (std::is_same_v<T, Options> ? 1 : 0)) == 1;

template<class... Options>
constexpr auto makeMetadataValues(Options... options)
{
	static_assert((uniqueMetadataType<Options, Options...> && ...), "Duplicate reflection metadata");
	const auto validate = [](const auto& option) {
		if constexpr (requires { option.validate(); })
		{
			option.validate();
		}
	};
	(validate(options), ...);
	return std::tuple{options...};
}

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
	{
		return Value::signedInteger(*signedNumber);
	}
	return Value::unsignedInteger(std::get<std::uint64_t>(number));
}

template<class T>
struct EnumMetadata
{
	static constexpr std::span<const EnumOption> options{};
};

template<class T>
struct ValueAdapter
{
	static_assert(!std::is_enum_v<T> || !std::ranges::empty(EnumMetadata<T>::options),
		"Marca la declaracion del enum con REFLECT_ENUM()");

	static constexpr Value::Type valueType()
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

	static Value read(const T& value)
	{
		if constexpr (std::is_same_v<T, bool>)
		{
			return Value::boolean(value);
		}
		else if constexpr (std::is_same_v<T, float>)
		{
			return Value::real(value);
		}
		else if constexpr (std::is_same_v<T, int>)
		{
			return Value::signedInteger(value);
		}
		else if constexpr (std::is_same_v<T, unsigned int>)
		{
			return Value::unsignedInteger(value);
		}
		else if constexpr (std::is_enum_v<T>)
		{
			return enumValue(enumNumber(value));
		}
		else
		{
			return Value::string(value);
		}
	}

	static bool write(T& destination, const Value& value)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			const auto* number = value.getIf<double>();
			constexpr double limit = std::numeric_limits<float>::max();
			if (!number || !(*number >= -limit && *number <= limit))
			{
				return false;
			}
			destination = static_cast<float>(*number);
		}
		else if constexpr (std::is_same_v<T, int> || std::is_same_v<T, unsigned int>)
		{
			const auto* integer = value.getIf<StoredInteger<T>>();
			if (!integer || !std::in_range<T>(*integer))
			{
				return false;
			}
			destination = static_cast<T>(*integer);
		}
		else if constexpr (std::is_enum_v<T>)
		{
			using Underlying = std::underlying_type_t<T>;
			const auto* integer = value.getIf<StoredInteger<Underlying>>();
			if (!integer)
			{
				return false;
			}
			const EnumNumber number = *integer;
			constexpr std::span<const EnumOption> options = EnumMetadata<T>::options;
			if (std::ranges::find(options, number, &EnumOption::number) == options.end())
			{
				return false;
			}
			destination = static_cast<T>(static_cast<Underlying>(*integer));
		}
		else
		{
			const auto* typedValue = value.getIf<T>();
			if (!typedValue)
			{
				return false;
			}
			destination = *typedValue;
		}
		return true;
	}
};

template<class T>
struct ValueAdapter<std::vector<T>>
{
	static constexpr Value::Type valueType() { return Value::Type::Array; }

	static Value read(const std::vector<T>& values)
	{
		Value::Array elements;
		elements.reserve(values.size());
		for (const auto& value : values)
			elements.push_back(ValueAdapter<T>::read(value));
		return Value::array(std::move(elements));
	}

	static bool write(std::vector<T>& destination, const Value& value)
	{
		const auto* elements = value.getIf<Value::Array>();
		if (!elements || elements->size() > destination.max_size())
		{
			return false;
		}

		std::vector<T> replacement;
		replacement.reserve(elements->size());
		for (const auto& element : *elements)
		{
			T converted{};
			if (!ValueAdapter<T>::write(converted, element))
			{
				return false;
			}
			replacement.push_back(std::move(converted));
		}
		destination.swap(replacement);
		return true;
	}
};

template<class T, class Compare, class Allocator>
struct ValueAdapter<std::map<std::string, T, Compare, Allocator>>
{
	using Map = std::map<std::string, T, Compare, Allocator>;

	static constexpr Value::Type valueType() { return Value::Type::Object; }

	static Value read(const Map& values)
	{
		Value::Object entries;
		for (const auto& [key, value] : values)
		{
			entries.emplace(key, ValueAdapter<T>::read(value));
		}
		return Value::object(std::move(entries));
	}

	static bool write(Map& destination, const Value& value)
	{
		const auto* entries = value.getIf<Value::Object>();
		if (!entries || entries->size() > destination.max_size())
		{
			return false;
		}

		Map replacement(destination.key_comp(), destination.get_allocator());
		for (const auto& [key, entry] : *entries)
		{
			T converted{};
			if (!ValueAdapter<T>::write(converted, entry))
			{
				return false;
			}
			if (!replacement.emplace(key, std::move(converted)).second)
			{
				return false;
			}
		}
		destination.swap(replacement);
		return true;
	}
};

template<class Owner>
struct Field
{
	using OwnerType = Owner;

	const char* name;
	Value::Type valueType;
	Value (*read)(const Owner&);
	bool (*write)(Owner&, const Value&);
	FieldMetadata metadata;
	std::span<const EnumOption> enumOptions;
};

// Borrowed reference. The object must outlive the reference and its use.
class InstanceRef
{
public:
	template<class Owner>
	static InstanceRef from(Owner& owner)
	{
		return InstanceRef(std::addressof(owner), typeid(Owner));
	}

	template<class Owner>
	Owner* get() const
	{
		return *m_type == typeid(Owner) ? static_cast<Owner*>(m_object) : nullptr;
	}

private:
	InstanceRef(void* object, const std::type_info& type)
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
	FieldMetadata metadata;
	std::span<const EnumOption> enumOptions;
	std::optional<Value> (*read)(InstanceRef);
	bool (*write)(InstanceRef, const Value&);
};

struct TypeDescriptor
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
		field.metadata,
		field.enumOptions,
		[](InstanceRef object) -> std::optional<Value> {
			const auto* owner = object.get<Owner>();
			if (!owner)
			{
				return std::nullopt;
			}
			return Fields[Index].read(*owner);
		},
		[](InstanceRef object, const Value& value) {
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
constexpr Field<Owner> reflect(const char* name, FieldMetadata metadata)
{
	using T = std::remove_cvref_t<decltype(std::declval<Owner&>().*Member)>;
	return {
		name,
		ValueAdapter<T>::valueType(),
		[](const Owner& owner) { return ValueAdapter<T>::read(owner.*Member); },
		[](Owner& owner, const Value& value) { return ValueAdapter<T>::write(owner.*Member, value); },
		metadata,
		EnumMetadata<T>::options,
	};
}

class ReflectionRegistry
{
public:
	// Registered field metadata must outlive the registry.
	void registerTypes(std::span<const TypeDescriptor> descriptors)
	{
		for (std::size_t index = 0; index < descriptors.size(); ++index)
		{
			const auto name = descriptors[index].name;
			const auto previous = descriptors.first(index);
			if (findType(name) || std::ranges::find(previous, name, &TypeDescriptor::name) != previous.end())
			{
				throw std::logic_error("Already registered type: " + std::string(name));
			}
		}
		m_types.insert(m_types.end(), descriptors.begin(), descriptors.end());
	}

	// Register all modules before retaining pointers or spans returned by lookups.
	const TypeDescriptor* findType(std::string_view name) const
	{
		const auto descriptor = std::ranges::find(m_types, name, &TypeDescriptor::name);
		return descriptor == m_types.end() ? nullptr : &*descriptor;
	}

	std::span<const TypeDescriptor> types() const
	{
		return m_types;
	}

private:
	std::vector<TypeDescriptor> m_types;
};

void registerBuiltInReflection(ReflectionRegistry& registry);
