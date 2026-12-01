#include <iostream>


#define REFLECT_COMPONENT()
#define REFLECT_FIELD(...)

REFLECT_COMPONENT()
struct Health
{
	REFLECT_FIELD()
	float current = 100.0f;
};

struct FloatField
{
	const char* name;
	float Health::* member;
};

#include "reflection.generated.h"

int main() {

	Health health;
	std::cout << field.name << ": " << health.*(field.member) << std::endl;
	health.*(field.member) = 75.0f;
	std::cout << field.name << ": " << health.*(field.member) << std::endl;

	return 0;
}