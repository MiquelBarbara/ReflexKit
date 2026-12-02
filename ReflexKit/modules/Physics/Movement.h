#pragma once

#include "../../Reflection.hpp"

REFLECT_TYPE()
struct Movement
{
	REFLECT_FIELD(Range(0.0f, 20.0f))
	float speed = 5.0f;

	REFLECT_FIELD()
	bool grounded = true;
};
