#pragma once

#include "../../Reflection.hpp"

REFLECT_TYPE()
struct AudioSource
{
	REFLECT_FIELD(Range(0.0f, 1.0f))
	float volume = 0.8f;

	REFLECT_FIELD()
	bool loop = false;
};
