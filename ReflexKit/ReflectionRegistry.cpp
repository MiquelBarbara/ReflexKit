#include "ReflectionRegistry.h"

#include <algorithm>
#include <stdexcept>
#include <string>

void ReflectionRegistry::registerComponents(std::span<const ComponentDescriptor> components)
{
	for (std::size_t index = 0; index < components.size(); ++index)
	{
		const auto name = components[index].name;
		const auto previous = components.first(index);
		if (findComponent(name) || std::ranges::find(previous, name, &ComponentDescriptor::name) != previous.end())
			throw std::logic_error("Already registered component: " + std::string(name));
	}
	m_components.insert(m_components.end(), components.begin(), components.end());
}

const ComponentDescriptor* ReflectionRegistry::findComponent(std::string_view name) const
{
	const auto descriptor = std::ranges::find(m_components, name, &ComponentDescriptor::name);
	return descriptor == m_components.end() ? nullptr : &*descriptor;
}

std::span<const ComponentDescriptor> ReflectionRegistry::components() const
{
	return m_components;
}
