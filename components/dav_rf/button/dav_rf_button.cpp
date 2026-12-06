#include "dav_rf_button.h"

namespace esphome {
namespace dav_rf {

void DavRfButton::press_action() {
  switch (this->command_) {
    case ButtonCommand::SNOOZE:
      this->hub_->send_fan(dav_rf::SNOOZE, false);
      break;
    case ButtonCommand::TIMER_1H:
      this->hub_->send_fan(dav_rf::TIMER_1H, true);
      break;
    case ButtonCommand::TIMER_3H:
      this->hub_->send_fan(dav_rf::TIMER_3H, true);
      break;
    case ButtonCommand::TIMER_6H:
      this->hub_->send_fan(dav_rf::TIMER_6H, true);
      break;
    case ButtonCommand::LIGHT_RESYNC:
      this->hub_->resync_light();
      break;
    case ButtonCommand::TREE_FLIP:
      this->hub_->flip_tree();
      break;
  }
}

}  // namespace dav_rf
}  // namespace esphome
