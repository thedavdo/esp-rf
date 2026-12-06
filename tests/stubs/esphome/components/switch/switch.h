#pragma once
#include "esphome/core/helpers.h"
namespace esphome { namespace switch_ {
class Switch { public: virtual ~Switch() {} bool state{false}; void turn_on() { write_state(true); } void turn_off() { write_state(false); } void publish_state(bool s) { state = s; publishes++; } int publishes{0};
 protected: virtual void write_state(bool state) = 0; optional<bool> get_initial_state_with_restore_mode() { return false; } };
} }
