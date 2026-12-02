#pragma once

#include "../../../Reflection.hpp"

REFLECT_TYPE()
struct SphereCollider
{
	REFLECT_FIELD(Range(0.1f, 10.0f))
	float radius = 0.5f;

	REFLECT_FIELD()
	bool isTrigger = false;
};
