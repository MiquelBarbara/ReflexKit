#include <iostream>
#include <optional>
#include <string>
#include <string_view>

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
};

struct FloatRange
{
	float minimum;
	float maximum;
};

struct FloatField
{
	const char* name;
	float Health::* member;
	std::optional<FloatRange> range;
};

#include "reflection.generated.h"

int main() {

	Health health;
	for (const auto& field : fields) {
		std::cout << field.name << ": " << health.*(field.member) << '\n';
		std::cout << "Range: " << (field.range ? std::to_string(field.range->minimum) + " to " + std::to_string(field.range->maximum) : "None") << '\n';
	}
	health.current = 75.0f;
	for (const auto& field : fields) {
		std::cout << field.name << ": " << health.*(field.member) << '\n';
	}

	return 0;
}
