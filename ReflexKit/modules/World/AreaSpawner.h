#pragma once

#include "../Gameplay/SpawnerSettings.h"

REFLECT_TYPE()
class AreaSpawner : public SpawnerSettings
{
public:
	REFLECT_FIELD()
	SpawnSettings spawn = {};
};
