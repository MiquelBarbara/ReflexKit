#pragma once

#include "Reflection.h"

const ComponentDescriptor* findComponent(std::string_view name);
std::span<const ComponentDescriptor> registeredComponents();
