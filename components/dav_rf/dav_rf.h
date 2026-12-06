#pragma once

#include <deque>
#include <functional>
#include <vector>

#include "esphome/components/remote_base/remote_base.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"

#include "protocol.h"

namespace esphome {
namespace dav_rf {

/// Owns the radio link: queues and sends commands, and decodes what the
/// handheld remotes send so the entities can follow them.
class DavRfHub : public Component, public remote_base::RemoteReceiverListener {
 public:
  void set_transmitter(remote_base::RemoteTransmitterBase *transmitter) { this->transmitter_ = transmitter; }

  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  /// Queue a fan command. `safe` sends it twice with two counter values, for
  /// commands where a double send is harmless (set speed, light on, ...).
  void send_fan(uint8_t cmd, bool safe);
  /// Queue a tree command. Returns false if it was dropped (boot quiet
  /// period or full queue), so the caller must not assume it went out.
  bool send_tree(uint8_t cmd);

  /// Called once per button press heard from the fan's handheld remote.
  void add_on_fan_command_callback(std::function<void(uint8_t)> &&callback) {
    this->fan_callbacks_.add(std::move(callback));
  }
  /// Called once per button press heard from the tree's handheld remote.
  void add_on_tree_command_callback(std::function<void(uint8_t)> &&callback) {
    this->tree_callbacks_.add(std::move(callback));
  }

  /// The light registers how to resync itself; the resync button calls it.
  void set_light_resync_callback(std::function<void()> &&callback) { this->light_resync_ = std::move(callback); }
  void resync_light() {
    if (this->light_resync_)
      this->light_resync_();
  }

  /// The tree switch registers how to flip its tracked state; the flip
  /// button calls it when the entity and the real tree disagree.
  void set_tree_flip_callback(std::function<void()> &&callback) { this->tree_flip_ = std::move(callback); }
  void flip_tree() {
    if (this->tree_flip_)
      this->tree_flip_();
  }

  bool on_receive(remote_base::RemoteReceiveData data) override;

 protected:
  struct Pending {
    bool tree;
    uint8_t cmd;
  };

  bool enqueue_(Pending pending);
  void transmit_(const std::vector<int32_t> &timings, uint32_t times, uint32_t wait_us);

  remote_base::RemoteTransmitterBase *transmitter_{nullptr};
  std::deque<Pending> queue_;
  uint32_t last_tx_ms_{0};

  uint8_t fan_ctr_{0};  // last counter value on air (ours or the remote's)

  // For ignoring the repeats within one button press.
  int fan_last_cmd_{-1};
  int fan_last_ctr_{-1};
  uint32_t fan_last_ms_{0};
  int tree_last_cmd_{-1};
  uint32_t tree_last_ms_{0};

  CallbackManager<void(uint8_t)> fan_callbacks_;
  CallbackManager<void(uint8_t)> tree_callbacks_;
  std::function<void()> light_resync_;
  std::function<void()> tree_flip_;
};

}  // namespace dav_rf
}  // namespace esphome
