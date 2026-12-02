#pragma once

#include "Reflection.h"

#include <vector>

class ReflectionRegistry
{
public:
	// Registered field metadata must outlive the registry.
	void registerComponents(std::span<const ComponentDescriptor> components);

	// Register all modules before retaining pointers or spans returned by lookups.
	const ComponentDescriptor* findComponent(std::string_view name) const;
	std::span<const ComponentDescriptor> components() const;

private:
	std::vector<ComponentDescriptor> m_components;
};
