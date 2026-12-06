#pragma once

#include "esphome/components/light/light_output.h"
#include "esphome/components/light/light_state.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"

#include "../dav_rf.h"

namespace esphome {
namespace dav_rf {

/// The fan's light. The remote can only switch it on/off, pick one of three
/// color presets, and step brightness up or down. This class remembers what
/// the real light is doing and sends whatever steps are needed to reach the
/// state Home Assistant asks for.
class DavRfLight : public light::LightOutput, public Component {
 public:
  void set_hub(DavRfHub *hub) { this->hub_ = hub; }

  void setup() override;
  void loop() override;
  void dump_config() override;

  light::LightTraits get_traits() override;
  void setup_state(light::LightState *state) override { this->state_ = state; }
  void write_state(light::LightState *state) override;

  /// Drive the light to full brightness, a known state.
  void resync();

 protected:
  void apply_();
  void on_remote_(uint8_t cmd);
  void publish_actual_();
  void save_();

  // What the real light is doing, as far as we know. Saved across reboots.
  struct Actual {
    bool on;
    uint8_t level;   // 0 (dimmest) to LIGHT_LEVELS - 1 (brightest)
    uint8_t preset;  // 0 warm, 1 neutral, 2 daylight
  } __attribute__((packed));

  DavRfHub *hub_{nullptr};
  light::LightState *state_{nullptr};
  ESPPreferenceObject pref_;
  Actual actual_{false, LIGHT_LEVELS - 1, 1};

  bool apply_pending_{false};
  uint32_t apply_at_ms_{0};
};

}  // namespace dav_rf
}  // namespace esphome
