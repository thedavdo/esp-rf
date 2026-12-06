#include "dav_rf.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome {
namespace dav_rf {

static const char *const TAG = "dav_rf";

// Nothing is transmitted this soon after boot, so restoring entity states
// can never make the fan or tree do something.
static const uint32_t BOOT_QUIET_MS = 15000;
// Pause between two queued transmissions.
static const uint32_t TX_GAP_MS = 120;
static const size_t MAX_QUEUE = 40;
// Repeats of one button press arrive within this window of each other.
static const uint32_t REPEAT_WINDOW_MS = 700;

void DavRfHub::dump_config() {
  ESP_LOGCONFIG(TAG, "DAV RF bridge:");
  ESP_LOGCONFIG(TAG, "  Fan remote ID: %02X %02X %02X", FAN_ID[0], FAN_ID[1], FAN_ID[2]);
}

bool DavRfHub::enqueue_(Pending pending) {
  if (millis() < BOOT_QUIET_MS) {
    ESP_LOGD(TAG, "Ignoring command 0x%02X during boot", pending.cmd);
    return false;
  }
  if (this->queue_.size() >= MAX_QUEUE) {
    ESP_LOGW(TAG, "Send queue full, dropping command 0x%02X", pending.cmd);
    return false;
  }
  this->queue_.push_back(pending);
  return true;
}

void DavRfHub::send_fan(uint8_t cmd, bool safe) {
  if (this->enqueue_({false, cmd}) && safe)
    this->enqueue_({false, cmd});
}

void DavRfHub::send_tree(uint8_t cmd) { this->enqueue_({true, cmd}); }

void DavRfHub::loop() {
  if (this->queue_.empty())
    return;
  if (millis() - this->last_tx_ms_ < TX_GAP_MS)
    return;

  const Pending pending = this->queue_.front();
  this->queue_.pop_front();

  if (pending.tree) {
    ESP_LOGD(TAG, "Sending tree command 0x%02X", pending.cmd);
    // The tree frame already contains its five repeats.
    this->transmit_(tree_frame(pending.cmd), 1, 0);
  } else {
    this->fan_ctr_ = next_ctr(this->fan_ctr_);
    ESP_LOGD(TAG, "Sending fan command 0x%02X ctr %u", pending.cmd, this->fan_ctr_);
    this->transmit_(fan_frame(pending.cmd, this->fan_ctr_), 5, 8000);
  }
  this->last_tx_ms_ = millis();
}

void DavRfHub::transmit_(const std::vector<int32_t> &timings, uint32_t times, uint32_t wait_us) {
  if (this->transmitter_ == nullptr)
    return;
  auto call = this->transmitter_->transmit();
  auto *data = call.get_data();
  data->set_carrier_frequency(0);
  data->reserve(timings.size());
  for (int32_t value : timings) {
    if (value > 0) {
      data->mark(value);
    } else {
      data->space(-value);
    }
  }
  call.set_send_times(times);
  call.set_send_wait(wait_us);
  call.perform();
}

bool DavRfHub::on_receive(remote_base::RemoteReceiveData data) {
  const auto &raw = data.get_raw_data();
  uint8_t cmd = 0;
  uint8_t ctr = 0;

  // The fan is checked first so the more forgiving tree decoder never gets
  // a chance to misread a fan frame.
  if (fan_decode(raw, cmd, ctr)) {
    // One press sends the same frame five times. A new press always has a
    // different counter, so "same command and counter, moments later" is a
    // repeat. (Comparing against fan_ctr_ alone is not enough: our own
    // transmissions move it, and could land on the remote's next value.)
    const uint32_t now = millis();
    const bool repeat = (cmd == this->fan_last_cmd_) && (ctr == this->fan_last_ctr_) &&
                        (now - this->fan_last_ms_ < REPEAT_WINDOW_MS);
    this->fan_last_cmd_ = cmd;
    this->fan_last_ctr_ = ctr;
    this->fan_last_ms_ = now;
    if (repeat)
      return true;
    this->fan_ctr_ = ctr;
    ESP_LOGI(TAG, "Fan remote: cmd 0x%02X ctr %u", cmd, ctr);
    this->fan_callbacks_.call(cmd);
    return true;
  }

  if (tree_decode(raw, cmd)) {
    const uint32_t now = millis();
    const bool repeat = (cmd == this->tree_last_cmd_) && (now - this->tree_last_ms_ < REPEAT_WINDOW_MS);
    this->tree_last_cmd_ = cmd;
    this->tree_last_ms_ = now;
    if (repeat)
      return true;
    ESP_LOGI(TAG, "Tree remote: cmd 0x%02X", cmd);
    this->tree_callbacks_.call(cmd);
    return true;
  }

  // Diagnostic: describe frame-sized receptions that nothing recognised.
  if (raw.size() >= 40) {
    ESP_LOGD(TAG, "Unmatched: %u values, starts %d %d %d %d %d %d, ends %d %d", (unsigned) raw.size(), (int) raw[0],
             (int) raw[1], (int) raw[2], (int) raw[3], (int) raw[4], (int) raw[5], (int) raw[raw.size() - 2],
             (int) raw[raw.size() - 1]);
  }
  return false;
}

}  // namespace dav_rf
}  // namespace esphome
