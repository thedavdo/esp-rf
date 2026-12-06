#pragma once
#include <set>
namespace esphome { namespace light {
enum class ColorMode { UNKNOWN, ON_OFF, BRIGHTNESS, COLOR_TEMPERATURE };
class LightTraits { public: void set_supported_color_modes(std::set<ColorMode> m) { modes = std::move(m); } void set_min_mireds(float v) { min_mireds = v; } void set_max_mireds(float v) { max_mireds = v; } std::set<ColorMode> modes; float min_mireds{0}, max_mireds{0}; };
class LightState;
class LightOutput { public: virtual ~LightOutput() {} virtual LightTraits get_traits() = 0; virtual void setup_state(LightState *state) {} virtual void write_state(LightState *state) = 0; };
} }
