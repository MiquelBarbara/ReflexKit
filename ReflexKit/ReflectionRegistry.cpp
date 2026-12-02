#include "ReflectionRegistry.h"

#include <algorithm>

#include "reflection.generated.h"

const ComponentDescriptor* findComponent(std::string_view name)
{
	const auto descriptor = std::ranges::find(componentDescriptors, name, &ComponentDescriptor::name);
	return descriptor == componentDescriptors.end() ? nullptr : &*descriptor;
}

std::span<const ComponentDescriptor> registeredComponents()
{
	return componentDescriptors;
}
