#pragma once

#include "../../Reflection.hpp"

REFLECT_TYPE()
struct SpawnSettings
{
	REFLECT_FIELD(Range(0.0f, 50.0f))
	float radius = 3.0f;

	REFLECT_FIELD()
	bool enabled = true;
};

REFLECT_TYPE()
struct SpawnerSettings
{
	REFLECT_FIELD()
	int maxActive = 4;
};
