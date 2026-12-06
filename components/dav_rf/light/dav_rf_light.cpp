#include "dav_rf_light.h"

#include <cmath>

#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome {
namespace dav_rf {

static const char *const TAG = "dav_rf.light";

// Matches the hub: nothing is sent this soon after boot.
static const uint32_t BOOT_QUIET_MS = 15000;
// Wait this long after the last change, so a dragged slider sends one set
// of commands instead of dozens.
static const uint32_t APPLY_DELAY_MS = 400;

void DavRfLight::setup() {
  this->pref_ = global_preferences->make_preference<Actual>(fnv1_hash("dav_rf_light_actual"));
  Actual saved{};
  if (this->pref_.load(&saved) && saved.level < LIGHT_LEVELS && saved.preset < 3)
    this->actual_ = saved;

  this->hub_->add_on_fan_command_callback([this](uint8_t cmd) { this->on_remote_(cmd); });
  this->hub_->set_light_resync_callback([this]() { this->resync(); });
}

void DavRfLight::dump_config() {
  ESP_LOGCONFIG(TAG, "DAV RF Light:");
  ESP_LOGCONFIG(TAG, "  Tracked state: %s, level %u of %d, preset %u", ONOFF(this->actual_.on), this->actual_.level,
                LIGHT_LEVELS - 1, this->actual_.preset);
}

light::LightTraits DavRfLight::get_traits() {
  auto traits = light::LightTraits();
  traits.set_supported_color_modes({light::ColorMode::COLOR_TEMPERATURE});
  traits.set_min_mireds(preset_mireds(2));  // daylight
  traits.set_max_mireds(preset_mireds(0));  // warm
  return traits;
}

// Home Assistant (or a restore at boot) changed the requested state.
void DavRfLight::write_state(light::LightState *state) {
  this->apply_pending_ = true;
  this->apply_at_ms_ = millis() + APPLY_DELAY_MS;
}

void DavRfLight::loop() {
  if (!this->apply_pending_)
    return;
  if ((int32_t) (millis() - this->apply_at_ms_) < 0)
    return;
  this->apply_pending_ = false;
  this->apply_();
}

// Bring the real light in line with what the light entity asks for.
void DavRfLight::apply_() {
  if (this->state_ == nullptr || millis() < BOOT_QUIET_MS)
    return;
  const auto &want = this->state_->remote_values;

  const bool on = want.is_on();
  if (on != this->actual_.on) {
    this->actual_.on = on;
    this->hub_->send_fan(on ? LIGHT_ON : LIGHT_OFF, true);
  }
  if (!on) {
    this->save_();
    return;
  }

  const float mireds = want.get_color_temperature();
  const int preset = mireds > 0.0f ? kelvin_to_preset(1000000.0f / mireds) : this->actual_.preset;
  if (preset != this->actual_.preset) {
    this->actual_.preset = preset;
    this->hub_->send_fan(PRESET_CMDS[preset], true);
  }

  const int level = brightness_to_level(want.get_brightness());
  while (this->actual_.level < level) {
    this->actual_.level++;
    this->hub_->send_fan(LIGHT_BRIGHTER, false);
  }
  while (this->actual_.level > level) {
    this->actual_.level--;
    this->hub_->send_fan(LIGHT_DIMMER, false);
  }
  this->save_();

  // Show the values the fan can actually produce (9 levels, 3 colors).
  if (std::fabs(want.get_brightness() - level_to_brightness(level)) > 0.01f ||
      std::fabs(mireds - preset_mireds(preset)) > 1.0f) {
    this->publish_actual_();
  }
}

// A button was pressed on the handheld remote. Update what we believe
// first, then the entity, so apply_() finds nothing to send.
void DavRfLight::on_remote_(uint8_t cmd) {
  const int preset = cmd_preset(cmd);
  if (cmd == LIGHT_ON || cmd == LIGHT_OFF) {
    this->actual_.on = (cmd == LIGHT_ON);
  } else if (preset >= 0) {
    this->actual_.preset = preset;
  } else if (cmd == LIGHT_BRIGHTER && this->actual_.on) {
    if (this->actual_.level < LIGHT_LEVELS - 1)
      this->actual_.level++;
  } else if (cmd == LIGHT_DIMMER && this->actual_.on) {
    if (this->actual_.level > 0)
      this->actual_.level--;
  } else {
    return;
  }
  this->save_();
  this->publish_actual_();
}

void DavRfLight::resync() {
  for (int i = 0; i < LIGHT_LEVELS; i++)
    this->hub_->send_fan(LIGHT_BRIGHTER, false);
  this->actual_.level = LIGHT_LEVELS - 1;
  this->save_();
  this->publish_actual_();
}

// Make the light entity show the tracked state.
void DavRfLight::publish_actual_() {
  if (this->state_ == nullptr)
    return;
  auto call = this->state_->make_call();
  call.set_state(this->actual_.on);
  call.set_brightness(level_to_brightness(this->actual_.level));
  call.set_color_temperature(preset_mireds(this->actual_.preset));
  call.set_transition_length(0);
  call.perform();
}

void DavRfLight::save_() { this->pref_.save(&this->actual_); }

}  // namespace dav_rf
}  // namespace esphome
