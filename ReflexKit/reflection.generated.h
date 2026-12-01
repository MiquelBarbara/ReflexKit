constexpr FloatField fields[] = {
    {"current", &Health::current, FloatRange{0.0f, 100.0f}},
    {"maximum", &Health::maximum, std::nullopt},
};
