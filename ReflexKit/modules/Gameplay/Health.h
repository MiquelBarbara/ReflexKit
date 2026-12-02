#pragma once

#include "../../ReflectionAnnotations.h"

#include <cstdint>
#include <string>

REFLECT_ENUM()
enum class HealthState : std::uint8_t
{
	Alive = 0,
	KnockedOut = 2,
	Dead = 5,
};

REFLECT_COMPONENT()
struct Health
{
	REFLECT_FIELD(Range(0.0f, 100.0f))
	float current = 100.0f;
	REFLECT_FIELD()
	float maximum = 100.0f;
	REFLECT_FIELD()
	bool invulnerable = false;
	REFLECT_FIELD()
	std::string displayName = "Player";
	REFLECT_FIELD()
	int armor = 10;
	REFLECT_FIELD()
	unsigned int lives = 3;
	REFLECT_FIELD()
	HealthState state = HealthState::Alive;
};
