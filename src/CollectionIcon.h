// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

// A collection's icon (docs/chest-ui.md): three white card masks, tinted apart. The front card
// takes the collection's colour; the middle and the back turn that colour's hue by kHueStep and
// twice it, red toward yellow. A grey (no saturation) is unchanged by the turn. The masks are
// collection/card-back, card-middle and card-front, drawn in that order.
namespace CollectionIcon
{
	inline constexpr float            kHueStep = 30.0f;  // degrees; provisional, changed here
	inline constexpr std::string_view kBack = "collection/card-back";
	inline constexpr std::string_view kMiddle = "collection/card-middle";
	inline constexpr std::string_view kFront = "collection/card-front";

	// `a_rgb` (0xRRGGBB) with its hue turned by `a_degrees`. Hue runs 0 at red, then yellow, green,
	// cyan, blue and magenta, and wraps.
	inline std::uint32_t ShiftHue(std::uint32_t a_rgb, float a_degrees)
	{
		const auto  channel = [](std::uint32_t a_value, int a_shift) { return static_cast<float>((a_value >> a_shift) & 0xFFu) / 255.0f; };
		float       red = channel(a_rgb, 16);
		float       green = channel(a_rgb, 8);
		float       blue = channel(a_rgb, 0);
		const float max = (std::max)(red, (std::max)(green, blue));
		const float min = (std::min)(red, (std::min)(green, blue));
		const float delta = max - min;
		float       hue = 0.0f;
		if (delta > 0.0f) {
			if (max == red) {
				hue = (green - blue) / delta + (green < blue ? 6.0f : 0.0f);
			} else if (max == green) {
				hue = (blue - red) / delta + 2.0f;
			} else {
				hue = (red - green) / delta + 4.0f;
			}
			hue /= 6.0f;
		}
		const float saturation = max == 0.0f ? 0.0f : delta / max;
		hue += a_degrees / 360.0f;
		hue -= std::floor(hue);

		if (saturation > 0.0f) {
			const float sector = hue * 6.0f;
			const int   index = static_cast<int>(sector);
			const float fraction = sector - static_cast<float>(index);
			const float fade = max * (1.0f - saturation);
			const float drop = max * (1.0f - saturation * fraction);
			const float rise = max * (1.0f - saturation * (1.0f - fraction));
			switch (index % 6) {
			case 0:
				red = max;
				green = rise;
				blue = fade;
				break;
			case 1:
				red = drop;
				green = max;
				blue = fade;
				break;
			case 2:
				red = fade;
				green = max;
				blue = rise;
				break;
			case 3:
				red = fade;
				green = drop;
				blue = max;
				break;
			case 4:
				red = rise;
				green = fade;
				blue = max;
				break;
			default:
				red = max;
				green = fade;
				blue = drop;
				break;
			}
		}
		const auto pack = [](float a_channel) {
			return static_cast<std::uint32_t>(std::lround(std::clamp(a_channel, 0.0f, 1.0f) * 255.0f));
		};
		return pack(red) << 16 | pack(green) << 8 | pack(blue);
	}
}
