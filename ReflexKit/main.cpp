#include "Reflection.hpp"
#include "metadata/AssetFilter.h"
#include "metadata/Category.h"
#include "metadata/Id.h"
#include "metadata/Label.h"
#include "metadata/Range.h"
#include "metadata/ReadOnly.h"
#include "metadata/Step.h"
#include "metadata/Suffix.h"
#include "metadata/Tooltip.h"
#include "metadata/Units.h"
#include "metadata/VisibleIf.h"
#include "modules/Assets/TextureImportSettings.h"
#include "modules/Gameplay/Health.h"
#include "modules/Physics/Movement.h"
#include "modules/Rendering/LodSettings.h"
#include "modules/World/AreaSpawner.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace metadata = ReflectionMetadata;

std::string_view inspectorControl(const FieldInfo& field)
{
	if (field.nestedType)
	{
		return "Struct";
	}
	if (!field.enumOptions.empty())
	{
		return "Dropdown";
	}

	switch (field.valueType)
	{
	case Value::Type::Boolean: return "Checkbox";
	case Value::Type::SignedInteger: return "Signed integer input";
	case Value::Type::UnsignedInteger: return "Unsigned integer input";
	case Value::Type::Real: return field.metadata.get<metadata::Range>() ? "Slider" : "Number input";
	case Value::Type::String: return "Text input";
	case Value::Type::Array: return "List";
	case Value::Type::Object: return "Dictionary";
	case Value::Type::Null: break;
	}
	return "Unknown control";
}

void printInspector(const TypeDescriptor& type)
{
	std::cout << type.name << '\n';
	for (const auto& field : type.fields)
	{
		const auto& options = field.metadata;
		const auto* label = options.get<metadata::Label>();
		std::cout << "  " << (label ? label->text : field.name) << ": " << inspectorControl(field);
		if (field.nestedType)
		{
			std::cout << " (" << field.nestedType().name << ')';
		}
		if (const auto* range = options.get<metadata::Range>(); field.valueType == Value::Type::Real && range)
		{
			std::cout << " [" << range->minimum << ", " << range->maximum << ']';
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
		if (const auto* category = options.get<metadata::Category>())
		{
			std::cout << " (category: " << category->name << ')';
		}
		if (const auto* tooltip = options.get<metadata::Tooltip>())
		{
			std::cout << " (tooltip: " << tooltip->text << ')';
		}
		if (const auto* step = options.get<metadata::Step>())
		{
			std::cout << " (step: " << step->increment << ')';
		}
		if (const auto* units = options.get<metadata::Units>())
		{
			std::cout << " (units: " << units->symbol << ')';
		}
		if (const auto* suffix = options.get<metadata::Suffix>())
		{
			std::cout << " (suffix: " << suffix->text << ')';
		}
		if (const auto* filter = options.get<metadata::AssetFilter>())
		{
			std::cout << " (asset: " << filter->assetType << ')';
		}
		if (const auto* condition = options.get<metadata::VisibleIf>())
		{
			std::cout << " (visible if " << condition->fieldName << " = " << condition->enumOption << ')';
		}
		if (options.get<metadata::ReadOnly>())
		{
			std::cout << " (read-only)";
		}
		if (options.get<metadata::Id>())
		{
			std::cout << " (id: " << metadata::persistentFieldId(field) << ')';
		}
		std::cout << '\n';
	}
}

bool isInspectorFieldVisible(const TypeDescriptor& type, const FieldInfo& field, InstanceRef object)
{
	const auto* condition = field.metadata.get<metadata::VisibleIf>();
	if (!condition)
	{
		return true;
	}
	const auto controller = std::ranges::find(type.fields, condition->fieldName, &FieldInfo::name);
	if (controller == type.fields.end())
	{
		return false;
	}
	const auto option = std::ranges::find(controller->enumOptions, condition->enumOption, &EnumOption::name);
	return option != controller->enumOptions.end() && controller->read(object) == enumValue(option->number);
}

bool writeInspectorField(const TypeDescriptor& type, const FieldInfo& field, InstanceRef object, const Value& value)
{
	return !field.metadata.get<metadata::ReadOnly>() && isInspectorFieldVisible(type, field, object)
		&& field.write(object, value);
}

bool editTextureImportSettings(const ReflectionRegistry& registry)
{
	const auto* type = registry.findType("TextureImportSettings");
	if (!type)
	{
		return false;
	}
	const auto filter = std::ranges::find(type->fields, "filter", &FieldInfo::name);
	const auto anisotropy = std::ranges::find(type->fields, "maxAnisotropy", &FieldInfo::name);
	const auto sourceWidth = std::ranges::find(type->fields, "sourceWidth", &FieldInfo::name);
	if (filter == type->fields.end() || anisotropy == type->fields.end() || sourceWidth == type->fields.end())
	{
		return false;
	}

	TextureImportSettings settings{};
	const auto settingsRef = InstanceRef::from(settings);
	const Value linear = enumValue(enumNumber(TextureFilter::Linear));
	const Value nearest = enumValue(enumNumber(TextureFilter::Nearest));
	if (filter->read(settingsRef) != linear || !writeInspectorField(*type, *filter, settingsRef, nearest)
		|| filter->read(settingsRef) != nearest || settings.filter != TextureFilter::Nearest)
	{
		return false;
	}

	std::cout << "TextureImportSettings.filter: Linear -> Nearest\n";
	const bool visibleBefore = isInspectorFieldVisible(*type, *anisotropy, settingsRef);
	const Value anisotropic = enumValue(enumNumber(TextureFilter::Anisotropic));
	if (!writeInspectorField(*type, *filter, settingsRef, anisotropic))
	{
		return false;
	}
	const bool visibleAfter = isInspectorFieldVisible(*type, *anisotropy, settingsRef);
	const bool rejectedWidth = !writeInspectorField(*type, *sourceWidth, settingsRef, Value::unsignedInteger(2048));
	std::cout << "TextureImportSettings.maxAnisotropy visible: " << visibleBefore << " -> " << visibleAfter << '\n';
	std::cout << "TextureImportSettings.sourceWidth edit rejected: " << rejectedWidth << '\n';
	if (visibleBefore || !visibleAfter || !rejectedWidth || settings.sourceWidth != 1024)
	{
		return false;
	}
	return true;
}

bool editLodSettings(const ReflectionRegistry& registry)
{
	const auto* type = registry.findType("LodSettings");
	if (!type)
	{
		return false;
	}
	const auto distances = std::ranges::find(type->fields, "lodDistances", &FieldInfo::name);
	const auto platformDistances = std::ranges::find(type->fields, "platformLodDistances", &FieldInfo::name);
	if (distances == type->fields.end() || distances->valueType != Value::Type::Array
		|| platformDistances == type->fields.end() || platformDistances->valueType != Value::Type::Object)
	{
		return false;
	}

	LodSettings settings{};
	const auto settingsRef = InstanceRef::from(settings);
	const Value initial = Value::array({Value::real(10.0), Value::real(20.0)});
	const Value replacement = Value::array({Value::real(1.0), Value::real(2.0)});
	if (distances->read(settingsRef) != initial || !writeInspectorField(*type, *distances, settingsRef, replacement))
	{
		return false;
	}

	const Value invalid = Value::array({Value::real(9.0), Value::boolean(true)});
	if (writeInspectorField(*type, *distances, settingsRef, invalid)
		|| distances->read(settingsRef) != replacement || settings.lodDistances != std::vector{1.0f, 2.0f})
	{
		return false;
	}

	std::cout << "LodSettings.lodDistances: [10, 20] -> [1, 2]\n";
	std::cout << "Rejected [9, true]; lodDistances remains [1, 2]\n";

	const Value initialMap = Value::object({{"Desktop", initial}});
	Value updatedMap = initialMap;
	updatedMap.set("Desktop", replacement);
	updatedMap.set("Mobile", Value::array({Value::real(5.0)}));
	if (platformDistances->read(settingsRef) != initialMap
		|| !writeInspectorField(*type, *platformDistances, settingsRef, updatedMap))
	{
		return false;
	}

	Value invalidMap = updatedMap;
	invalidMap.set("Desktop", Value::array({Value::real(9.0)}));
	invalidMap.set("Mobile", Value::boolean(true));
	if (writeInspectorField(*type, *platformDistances, settingsRef, invalidMap)
		|| platformDistances->read(settingsRef) != updatedMap)
	{
		return false;
	}

	std::cout << "LodSettings.platformLodDistances: Desktop [1, 2], Mobile [5]\n";
	std::cout << "Rejected invalid Mobile entry; platformLodDistances is unchanged\n";
	return true;
}

bool editAreaSpawner(const ReflectionRegistry& registry)
{
	const auto* type = registry.findType("AreaSpawner");
	if (!type)
	{
		return false;
	}
	const auto* maxActive = type->findField("maxActive");
	const auto* spawn = type->findField("spawn");
	if (!maxActive || !spawn || !spawn->nestedType || !spawn->nestedObject)
	{
		return false;
	}

	AreaSpawner spawner{};
	const auto instance = InstanceRef::from(spawner);
	if (maxActive->read(instance) != Value::signedInteger(4)
		|| !writeInspectorField(*type, *maxActive, instance, Value::signedInteger(8)) || spawner.maxActive != 8)
	{
		return false;
	}

	const auto& spawnType = spawn->nestedType();
	const auto child = spawn->nestedObject(instance);
	const auto* radius = spawnType.findField("radius");
	if (!child || !radius || radius->read(*child) != Value::real(3.0)
		|| !writeInspectorField(spawnType, *radius, *child, Value::real(6.0)))
	{
		return false;
	}

	const Value expected = Value::object({{"radius", Value::real(6.0)}, {"enabled", Value::boolean(true)}});
	const Value invalid = Value::object({{"enabled", Value::boolean(false)}, {"radius", Value::boolean(false)}});
	if (spawn->read(instance) != expected || writeInspectorField(*type, *spawn, instance, invalid)
		|| spawn->read(instance) != expected)
	{
		return false;
	}

	const Value patch = Value::object({{"radius", Value::real(7.0)}});
	const auto readOnly = InstanceRef::from(std::as_const(spawner));
	const auto readOnlyChild = spawn->nestedObject(readOnly);
	if (!readOnlyChild || radius->read(*readOnlyChild) != Value::real(6.0)
		|| radius->write(*readOnlyChild, Value::real(9.0))
		|| maxActive->write(readOnly, Value::signedInteger(1))
		|| maxActive->read(*child) || maxActive->write(*child, Value::signedInteger(1)))
	{
		return false;
	}
	if (!writeInspectorField(*type, *spawn, instance, patch) || spawner.spawn.radius != 7.0f || !spawner.spawn.enabled)
	{
		return false;
	}

	std::cout << "AreaSpawner.maxActive (inherited): 4 -> 8\n";
	std::cout << "AreaSpawner.spawn.radius: 3 -> 6 -> 7\n";
	std::cout << "Rejected invalid spawn patch; previous settings preserved\n";
	return true;
}

int main()
{
	ReflectionRegistry registry;
	registerBuiltInReflection(registry);

	Health health{};
	const auto healthRef = InstanceRef::from(health);
	const auto* healthDescriptor = registry.findType("Health");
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
			{
				std::cout << "  selected: " << option->name << '\n';
			}
		}
		else if (const auto* number = value.getIf<double>())
		{
			std::cout << *number;
			if (const auto* range = field.metadata.get<metadata::Range>())
			{
				std::cout << " [" << range->minimum << ", " << range->maximum << ']';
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

	const auto* movementType = registry.findType("Movement");
	if (!movementType)
	{
		std::cerr << "Movement is missing from the registry\n";
		return 1;
	}

	std::cout << "\nInspector controls\n";
	for (const auto& descriptor : registry.types())
		printInspector(descriptor);
	std::cout << "Missing: " << (registry.findType("Missing") == nullptr ? "not found" : "found") << '\n';

	const auto speed = std::ranges::find(movementType->fields, "speed", &FieldInfo::name);
	if (speed == movementType->fields.end())
	{
		std::cerr << "Movement.speed is missing from the registry\n";
		return 1;
	}

	Movement movement{};
	const auto movementRef = InstanceRef::from(movement);
	const auto before = speed->read(movementRef);
	const bool wroteSpeed = speed->write(movementRef, Value::real(8.0));
	const auto after = speed->read(movementRef);
	const bool rejectedHealthRead = !speed->read(healthRef);
	const bool rejectedHealthWrite = !speed->write(healthRef, Value::real(12.0));

	const auto* initialSpeed = before ? before->getIf<double>() : nullptr;
	const auto* updatedSpeed = after ? after->getIf<double>() : nullptr;
	if (initialSpeed && updatedSpeed)
	{
		std::cout << "Movement.speed: " << *initialSpeed << " -> " << *updatedSpeed << '\n';
	}
	std::cout << "Rejected Health read: " << rejectedHealthRead << '\n';
	std::cout << "Rejected Health write: " << rejectedHealthWrite << '\n';

	if (!editTextureImportSettings(registry))
	{
		std::cerr << "Unable to edit TextureImportSettings.filter through reflection\n";
		return 1;
	}
	if (!editLodSettings(registry))
	{
		std::cerr << "Unable to verify LodSettings through reflection\n";
		return 1;
	}
	if (!editAreaSpawner(registry))
	{
		std::cerr << "Unable to verify AreaSpawner through reflection\n";
		return 1;
	}

	return initialSpeed && *initialSpeed == 5.0 && wroteSpeed && updatedSpeed && *updatedSpeed == 8.0
		&& rejectedHealthRead && rejectedHealthWrite ? 0 : 1;
}
