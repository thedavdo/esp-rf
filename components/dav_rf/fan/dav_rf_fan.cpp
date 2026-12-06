#include "dav_rf_fan.h"

#include "esphome/core/log.h"

namespace esphome {
namespace dav_rf {

static const char *const TAG = "dav_rf.fan";

void DavRfFan::setup() {
  // Restoring only updates the entity; nothing is transmitted.
  auto restore = this->restore_state_();
  if (restore.has_value())
    restore->apply(*this);

  this->hub_->add_on_fan_command_callback([this](uint8_t cmd) { this->on_remote_(cmd); });
}

void DavRfFan::dump_config() { LOG_FAN("", "DAV RF Fan", this); }

fan::FanTraits DavRfFan::get_traits() {
  // oscillation, speed, direction, speed count
  return fan::FanTraits(false, true, true, 6);
}

void DavRfFan::control(const fan::FanCall &call) {
  const bool state_given = call.get_state().has_value();
  const bool speed_given = call.get_speed().has_value();
  const bool direction_changed = call.get_direction().has_value() && *call.get_direction() != this->direction;

  if (state_given)
    this->state = *call.get_state();
  if (speed_given)
    this->speed = *call.get_speed();
  if (call.get_direction().has_value())
    this->direction = *call.get_direction();

  if (!this->state) {
    if (state_given)
      this->hub_->send_fan(FAN_OFF, true);
  } else if (state_given || speed_given) {
    this->hub_->send_fan(speed_cmd(this->speed), true);
  }
  // Reverse is a toggle on this remote, so it is sent exactly once.
  if (direction_changed)
    this->hub_->send_fan(REVERSE, false);

  this->publish_state();
}

// A button was pressed on the handheld remote: follow it without sending.
void DavRfFan::on_remote_(uint8_t cmd) {
  const int speed = cmd_speed(cmd);
  if (speed > 0) {
    this->state = true;
    this->speed = speed;
  } else if (cmd == FAN_OFF) {
    this->state = false;
  } else if (cmd == REVERSE) {
    this->direction =
        this->direction == fan::FanDirection::FORWARD ? fan::FanDirection::REVERSE : fan::FanDirection::FORWARD;
  } else {
    return;
  }
  this->publish_state();
}

}  // namespace dav_rf
}  // namespace esphome
