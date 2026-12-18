// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string_view>

// A group's icon: two white masks, tinted apart. The left figure takes the group's colour.
// The right figure is that colour with 20% black mixed in, each channel rounded half away from
// zero, the same rounding SituationIcon::Darken uses. The masks are group/person-left and
// group/person-right, drawn in that order, which is the source SVG's: where they overlap, the
// right figure is in front.
namespace GroupIcon
{
	inline constexpr std::string_view kLeft = "group/person-left";
	inline constexpr std::string_view kRight = "group/person-right";
	inline constexpr int              kRightBlack = 20;  // percent of black mixed into the right figure

	// `a_rgb` (0xRRGGBB) with each channel brought toward black by `a_percent` (0 to 100).
	inline std::uint32_t Darken(std::uint32_t a_rgb, int a_percent)
	{
		const auto channel = [a_percent](std::uint32_t a_value, int a_shift) {
			const auto color = (a_value >> a_shift) & 0xFFu;
			return (color * static_cast<std::uint32_t>(100 - a_percent) + 50u) / 100u;
		};
		return static_cast<std::uint32_t>(channel(a_rgb, 16) << 16 | channel(a_rgb, 8) << 8 | channel(a_rgb, 0));
	}

	// The right figure's colour: `a_rgb` with kRightBlack mixed in.
	inline std::uint32_t RightRgb(std::uint32_t a_rgb)
	{
		return Darken(a_rgb, kRightBlack);
	}
}
