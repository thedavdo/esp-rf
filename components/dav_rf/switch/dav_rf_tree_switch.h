#pragma once

#include "esphome/components/switch/switch.h"
#include "esphome/core/component.h"

#include "../dav_rf.h"

namespace esphome {
namespace dav_rf {

/// The tree remote has one power button that toggles, so this state is
/// tracked, not read back. It follows the handheld remote when heard.
class DavRfTreeSwitch : public switch_::Switch, public Component {
 public:
  void set_hub(DavRfHub *hub) { this->hub_ = hub; }

  void setup() override;
  void dump_config() override;

 protected:
  void write_state(bool state) override;

  DavRfHub *hub_{nullptr};
};

}  // namespace dav_rf
}  // namespace esphome
