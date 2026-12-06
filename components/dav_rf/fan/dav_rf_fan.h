#pragma once

#include "esphome/components/fan/fan.h"
#include "esphome/core/component.h"

#include "../dav_rf.h"

namespace esphome {
namespace dav_rf {

class DavRfFan : public fan::Fan, public Component {
 public:
  void set_hub(DavRfHub *hub) { this->hub_ = hub; }

  void setup() override;
  void dump_config() override;
  fan::FanTraits get_traits() override;

 protected:
  void control(const fan::FanCall &call) override;
  void on_remote_(uint8_t cmd);

  DavRfHub *hub_{nullptr};
};

}  // namespace dav_rf
}  // namespace esphome
