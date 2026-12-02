#include "examples/Health.h"
#include "examples/Movement.h"

template<> struct EnumMetadata<HealthState> {
    static constexpr EnumOption options[] = {
        {"Alive", enumNumber(HealthState::Alive)},
        {"KnockedOut", enumNumber(HealthState::KnockedOut)},
        {"Dead", enumNumber(HealthState::Dead)},
    };
};

constexpr Field<Health> HealthFields[] = {
    reflect<Health, &Health::current>("current", FloatRange{0.0f, 100.0f}),
    reflect<Health, &Health::maximum>("maximum", std::nullopt),
    reflect<Health, &Health::invulnerable>("invulnerable", std::nullopt),
    reflect<Health, &Health::displayName>("displayName", std::nullopt),
    reflect<Health, &Health::armor>("armor", std::nullopt),
    reflect<Health, &Health::lives>("lives", std::nullopt),
    reflect<Health, &Health::state>("state", std::nullopt),
};
constexpr auto HealthFieldInfo = describeFields<HealthFields>();

constexpr Field<Movement> MovementFields[] = {
    reflect<Movement, &Movement::speed>("speed", FloatRange{0.0f, 20.0f}),
    reflect<Movement, &Movement::grounded>("grounded", std::nullopt),
};
constexpr auto MovementFieldInfo = describeFields<MovementFields>();

constexpr std::array<ComponentDescriptor, 2> componentDescriptors = {{
    {"Health", HealthFieldInfo},
    {"Movement", MovementFieldInfo},
}};
