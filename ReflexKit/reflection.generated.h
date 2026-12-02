constexpr Field fields[] = {
    reflect<&Health::current>("current", FloatRange{0.0f, 100.0f}),
    reflect<&Health::maximum>("maximum", std::nullopt),
    reflect<&Health::invulnerable>("invulnerable", std::nullopt),
    reflect<&Health::displayName>("displayName", std::nullopt),
    reflect<&Health::armor>("armor", std::nullopt),
};
