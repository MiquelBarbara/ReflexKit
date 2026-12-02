#pragma once

#include "../../Reflection.hpp"

#include <map>
#include <string>
#include <vector>

REFLECT_TYPE()
struct LodSettings
{
	REFLECT_FIELD()
	std::vector<float> lodDistances = {10.0f, 20.0f};

	REFLECT_FIELD()
	std::map<std::string, std::vector<float>> platformLodDistances = {{"Desktop", {10.0f, 20.0f}}};
};
