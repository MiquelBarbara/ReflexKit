#include "BuiltInReflection.h"
#include "ReflectionRegistry.h"
#include "modules/Gameplay/Health.h"
#include "modules/Physics/Movement.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <variant>

std::string_view inspectorControl(const FieldInfo& field)
{
	if (!field.enumOptions.empty())
		return "Dropdown";

	switch (field.valueType)
	{
	case Value::Type::Boolean: return "Checkbox";
	case Value::Type::SignedInteger: return "Signed integer input";
	case Value::Type::UnsignedInteger: return "Unsigned integer input";
	case Value::Type::Real: return field.range ? "Slider" : "Number input";
	case Value::Type::String: return "Text input";
	case Value::Type::Null:
	case Value::Type::Object:
	case Value::Type::Array:
		break;
	}
	return "Unknown control";
}

void printInspector(const ComponentDescriptor& component)
{
	std::cout << component.name << '\n';
	for (const auto& field : component.fields)
	{
		std::cout << "  " << field.name << ": " << inspectorControl(field);
		if (field.valueType == Value::Type::Real && field.range)
		{
			std::cout << " [" << field.range->minimum << ", " << field.range->maximum << ']';
		}
		else if (!field.enumOptions.empty())
		{
			std::string_view separator = " [";
			for (const auto& option : field.enumOptions)
			{
				std::cout << separator << option.name;
				separator = ", ";
			}
			std::cout << ']';
		}
		std::cout << '\n';
	}
}

int main()
{
	ReflectionRegistry registry;
	registerBuiltInReflection(registry);

	Health health{};
	const auto healthRef = ComponentRef::from(health);
	const auto* healthDescriptor = registry.findComponent("Health");
	if (!healthDescriptor)
	{
		std::cerr << "Health is missing from the registry\n";
		return 1;
	}

	std::cout << std::boolalpha;
	for (const auto& field : healthDescriptor->fields)
	{
		const auto result = field.read(healthRef);
		if (!result)
		{
			std::cerr << "Unable to read Health." << field.name << '\n';
			return 1;
		}
		const Value& value = *result;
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
			std::cout << "  write(2): " << field.write(healthRef, Value::unsignedInteger(2)) << '\n';
			std::cout << "  write(3): " << field.write(healthRef, Value::unsignedInteger(3)) << '\n';
			const auto selected = field.read(healthRef);
			const auto option = std::ranges::find_if(field.enumOptions, [&selected](const EnumOption& entry) {
				return selected == enumValue(entry.number);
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
			std::cout << "  write(true): " << field.write(healthRef, Value::boolean(true)) << '\n';
			std::cout << "  write(1.0): " << field.write(healthRef, Value::real(1.0)) << '\n';
			std::cout << "  remains true: " << (field.read(healthRef) == Value::boolean(true)) << '\n';
		}
		else if (const auto* text = value.getIf<std::string>())
		{
			std::cout << *text << '\n';
			std::cout << "  write(Boss): " << field.write(healthRef, Value::string("Boss")) << '\n';
			std::cout << "  write(true): " << field.write(healthRef, Value::boolean(true)) << '\n';
			std::cout << "  remains Boss: " << (field.read(healthRef) == Value::string("Boss")) << '\n';
		}
		else if (const auto* integer = value.getIf<std::int64_t>())
		{
			std::cout << *integer << '\n';
			std::cout << "  write(20): " << field.write(healthRef, Value::signedInteger(20)) << '\n';
			std::cout << "  write(true): " << field.write(healthRef, Value::boolean(true)) << '\n';
			std::cout << "  remains 20: " << (field.read(healthRef) == Value::signedInteger(20)) << '\n';
		}
		else if (const auto* integer = value.getIf<std::uint64_t>())
		{
			std::cout << *integer << '\n';
			std::cout << "  write(5): " << field.write(healthRef, Value::unsignedInteger(5)) << '\n';
			std::cout << "  write(-1): " << field.write(healthRef, Value::signedInteger(-1)) << '\n';
			std::cout << "  write(4294967296): " << field.write(healthRef, Value::unsignedInteger(4'294'967'296ULL)) << '\n';
			std::cout << "  remains 5: " << (field.read(healthRef) == Value::unsignedInteger(5)) << '\n';
		}
		else
		{
			std::cout << "(unknown type)\n";
		}
	}

	const auto* component = registry.findComponent("Movement");
	if (!component)
	{
		std::cerr << "Movement is missing from the registry\n";
		return 1;
	}

	std::cout << "\nInspector controls\n";
	for (const auto& descriptor : registry.components())
		printInspector(descriptor);
	std::cout << "Missing: " << (registry.findComponent("Missing") == nullptr ? "not found" : "found") << '\n';

	const auto speed = std::ranges::find(component->fields, "speed", &FieldInfo::name);
	if (speed == component->fields.end())
	{
		std::cerr << "Movement.speed is missing from the registry\n";
		return 1;
	}

	Movement movement{};
	const auto movementRef = ComponentRef::from(movement);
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
