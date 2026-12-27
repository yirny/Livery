// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CollectionIcon.h"
#include "OutfitIcons.h"

#include <array>
#include <cstdint>
#include <string_view>

// A situation's star (docs/situation-management-ui.md): three white masks, tinted apart. The
// top-left face takes the situation's colour. The top-right and left faces share one tint, and
// the right and bottom faces share another. A grey named below is only darkened. Any other
// colour turns its hue (CollectionIcon::ShiftHue, red toward yellow) and then darkens 5%.
// The masks are situation/star-outer, star-inner and star-top, drawn in that order.
namespace SituationIcon
{
	inline constexpr std::string_view kOuter = "situation/star-outer";  // top-right and left
	inline constexpr std::string_view kInner = "situation/star-inner";  // right and bottom
	inline constexpr std::string_view kTop = "situation/star-top";      // top-left, the colour as chosen

	// One mask and the colour it is drawn in (0xRRGGBB).
	struct Face
	{
		std::string_view key;
		std::uint32_t    rgb = 0;
	};

	// `a_rgb` with each channel brought toward black by `a_percent` (0 to 100), half away from zero.
	inline std::uint32_t Darken(std::uint32_t a_rgb, int a_percent)
	{
		const auto channel = [a_percent](std::uint32_t a_value, int a_shift) {
			const auto color = (a_value >> a_shift) & 0xFFu;
			return (color * static_cast<std::uint32_t>(100 - a_percent) + 50u) / 100u;
		};
		return static_cast<std::uint32_t>(channel(a_rgb, 16) << 16 | channel(a_rgb, 8) << 8 | channel(a_rgb, 0));
	}

	// How the two shared faces leave the chosen colour: a hue turn in degrees (0 for none), then
	// a darkening in percent. Outer is the top-right and left; inner is the right and bottom.
	struct Shift
	{
		int outerDegrees = 0;
		int innerDegrees = 0;
		int outerDark = 0;
		int innerDark = 0;
	};

	// The turn for a palette key. Bone white, Nordic silver and Ash grey darken 15% and 10%.
	// Ebony black darkens 10% and 5%. Snowberry red, Luna yellow, Dwarven gold and Glass teal, and
	// their light, dark and muted keys, turn −20° and −10°. Sheogorath pink turns −20° and +20°.
	// Every other key turns +20° and +10°. A key not in the palette is bone white's.
	inline Shift ShiftOf(std::string_view a_key)
	{
		const auto prefixed = [a_key](std::string_view a_prefix) { return a_key.starts_with(a_prefix); };
		if (a_key == "ink-black") {
			return { .outerDark = 10, .innerDark = 5 };
		}
		if (prefixed("bone-white")) {
			return { .outerDark = 15, .innerDark = 10 };
		}
		if (prefixed("snowberry-red") || prefixed("luna-yellow") || prefixed("dwarven-gold") || prefixed("glass-teal")) {
			return { .outerDegrees = -20, .innerDegrees = -10, .outerDark = 5, .innerDark = 5 };
		}
		if (prefixed("sheogorath-pink")) {
			return { .outerDegrees = -20, .innerDegrees = 20, .outerDark = 5, .innerDark = 5 };
		}
		return { .outerDegrees = 20, .innerDegrees = 10, .outerDark = 5, .innerDark = 5 };
	}

	inline std::uint32_t FaceColor(std::uint32_t a_rgb, int a_degrees, int a_dark)
	{
		const auto turned = a_degrees == 0 ? a_rgb : CollectionIcon::ShiftHue(a_rgb, static_cast<float>(a_degrees));
		return Darken(turned, a_dark);
	}

	// The three faces of the colour `a_color` names (OutfitIcons::ColorOf: bone white for a key
	// not in the palette), outer, inner, then the top-left.
	inline std::array<Face, 3> Faces(std::string_view a_color)
	{
		const auto& color = OutfitIcons::ColorOf(a_color);
		const auto  shift = ShiftOf(color.key);
		return { {
			{ kOuter, FaceColor(color.rgb, shift.outerDegrees, shift.outerDark) },
			{ kInner, FaceColor(color.rgb, shift.innerDegrees, shift.innerDark) },
			{ kTop, color.rgb },
		} };
	}
}
