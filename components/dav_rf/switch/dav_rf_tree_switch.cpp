#include "dav_rf_tree_switch.h"

#include "esphome/core/log.h"

namespace esphome {
namespace dav_rf {

static const char *const TAG = "dav_rf.switch";

void DavRfTreeSwitch::setup() {
  // Restoring only updates the entity; nothing is transmitted.
  auto initial = this->get_initial_state_with_restore_mode();
  if (initial.has_value())
    this->publish_state(*initial);

  this->hub_->add_on_tree_command_callback([this](uint8_t cmd) {
    // Only power is tracked. Mode presses do not change on/off.
    if (cmd == TREE_POWER)
      this->publish_state(!this->state);
  });
}

void DavRfTreeSwitch::dump_config() { LOG_SWITCH("", "DAV RF Tree", this); }

void DavRfTreeSwitch::write_state(bool state) {
  // One power command toggles the tree, so send only on a real change.
  if (state != this->state)
    this->hub_->send_tree(TREE_POWER);
  this->publish_state(state);
}

}  // namespace dav_rf
}  // namespace esphome
