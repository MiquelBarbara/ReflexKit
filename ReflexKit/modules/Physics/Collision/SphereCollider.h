#pragma once

#include "../../../ReflectionAnnotations.h"

REFLECT_COMPONENT()
struct SphereCollider
{
	REFLECT_FIELD(Range(0.1f, 10.0f))
	float radius = 0.5f;

	REFLECT_FIELD()
	bool isTrigger = false;
};
