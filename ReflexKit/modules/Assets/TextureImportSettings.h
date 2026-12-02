#pragma once

#include "../../Reflection.hpp"

#include <cstdint>
#include <string>

REFLECT_ENUM()
enum class TextureFilter : std::uint8_t
{
	Nearest,
	Linear,
	Anisotropic,
};

REFLECT_TYPE()
struct TextureImportSettings
{
	REFLECT_FIELD(Label("Filtro"), Tooltip("Controla el muestreo, incluida la interpolacion"), Category("Filtrado"), Id("texture.filter"))
	TextureFilter filter = TextureFilter::Linear;

	REFLECT_FIELD()
	bool generateMipmaps = true;

	REFLECT_FIELD(Range(1.0f, 16.0f), Step(1.0f), Units("x"), VisibleIf("filter", "Anisotropic"))
	float maxAnisotropy = 4.0f;

	REFLECT_FIELD(ReadOnly(), Suffix("px"))
	unsigned int sourceWidth = 1024;

	REFLECT_FIELD(AssetFilter("Texture"))
	std::string alphaMask = "";
};
