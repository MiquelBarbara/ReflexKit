#pragma once
#include <iostream>

struct Health
{
	float current = 100.0f;
};

struct FloatField
{
	const char* name;
	float Health::* member;
};

constexpr FloatField field{ "current", &Health::current };

int main() {

	Health health;
	std::cout << field.name << ": " << health.*(field.member) << std::endl;
	health.*(field.member) = 75.0f;
	std::cout << field.name << ": " << health.*(field.member) << std::endl;

	return 0;
}