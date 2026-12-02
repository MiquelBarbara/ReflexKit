#pragma once

#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

class Value
{
public:
    enum class Type : std::uint8_t
    {
        Null, Boolean, UnsignedInteger, SignedInteger, Real, String, Object, Array
    };

    using Object = std::map<std::string, Value>;
    using Array = std::vector<Value>;

    Value() = default;

    static Value boolean(bool value) { return Value(value); }
    static Value unsignedInteger(std::uint64_t value) { return Value(value); }
    static Value signedInteger(std::int64_t value) { return Value(value); }
    static Value real(double value) { return Value(value); }
    static Value string(std::string value) { return Value(std::move(value)); }
    static Value object(Object value = {}) { return Value(std::move(value)); }
    static Value array(Array value = {}) { return Value(std::move(value)); }

    Type type() const
    {
        if (m_data.valueless_by_exception())
        {
            throw std::logic_error("Value has no active type");
        }
        return static_cast<Type>(m_data.index());
    }

    template<typename T>
    const T* getIf() const noexcept { return std::get_if<T>(&m_data); }

    template<typename T>
    T* getIf() noexcept { return std::get_if<T>(&m_data); }

    const Value* find(const std::string& name) const
    {
        const auto* values = getIf<Object>();
        if (!values)
        {
            return nullptr;
        }
        const auto it = values->find(name);
        return it == values->end() ? nullptr : &it->second;
    }

    Value* find(const std::string& name)
    {
        auto* values = getIf<Object>();
        if (!values)
        {
            return nullptr;
        }
        const auto it = values->find(name);
        return it == values->end() ? nullptr : &it->second;
    }

    void set(const std::string& name, Value value)
    {
        auto* values = getIf<Object>();
        if (!values)
        {
            throw std::logic_error("Value is not an object");
        }
        values->insert_or_assign(name, std::move(value));
    }

    // Equality checks the type and uses ordinary floating-point equality.
    bool operator==(const Value& other) const { return m_data == other.m_data; }

private:
    // Keep the alternatives in the same order as Type.
    using Storage = std::variant<std::monostate, bool, std::uint64_t, std::int64_t, double, std::string, Object, Array>;

    template<typename T>
    explicit Value(T value) : m_data(std::in_place_type<T>, std::move(value)) {}

    Storage m_data;
};
