#pragma once

#include "esphome/components/button/button.h"

#include "../dav_rf.h"

namespace esphome {
namespace dav_rf {

enum class ButtonCommand : uint8_t {
  SNOOZE,
  TIMER_1H,
  TIMER_3H,
  TIMER_6H,
  LIGHT_RESYNC,  // drive the light to full brightness, a known state
  TREE_FLIP,     // flip the tree's tracked on/off state without sending
};

class DavRfButton : public button::Button {
 public:
  void set_hub(DavRfHub *hub) { this->hub_ = hub; }
  void set_command(ButtonCommand command) { this->command_ = command; }

 protected:
  void press_action() override;

  DavRfHub *hub_{nullptr};
  ButtonCommand command_{ButtonCommand::SNOOZE};
};

}  // namespace dav_rf
}  // namespace esphome
