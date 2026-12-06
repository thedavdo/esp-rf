#pragma once
#include <cstdint>
#include <vector>
namespace esphome { namespace remote_base {
using RawTimings = std::vector<int32_t>;
class RemoteTransmitData { public: void mark(uint32_t l) { data_.push_back(l); } void space(uint32_t l) { data_.push_back(-(int32_t) l); } void set_carrier_frequency(uint32_t f) { carrier_ = f; } void reserve(uint32_t n) { data_.reserve(n); } const RawTimings &get_data() const { return data_; } protected: RawTimings data_; uint32_t carrier_{0}; };
class RemoteTransmitterBase { public: virtual ~RemoteTransmitterBase() {}
  class TransmitCall { public: explicit TransmitCall(RemoteTransmitterBase *p) : parent_(p) {} RemoteTransmitData *get_data() { return &parent_->temp_; } void set_send_times(uint32_t t) { times_ = t; } void set_send_wait(uint32_t w) { wait_ = w; } void perform() { parent_->send_(times_, wait_); } protected: RemoteTransmitterBase *parent_; uint32_t times_{1}; uint32_t wait_{0}; };
  TransmitCall transmit() { temp_ = RemoteTransmitData(); return TransmitCall(this); }
  virtual void send_(uint32_t times, uint32_t wait) = 0; RemoteTransmitData temp_; };
class RemoteReceiveData { public: explicit RemoteReceiveData(const RawTimings &d) : data_(d) {} const RawTimings &get_raw_data() const { return data_; } protected: const RawTimings &data_; };
class RemoteReceiverListener { public: virtual bool on_receive(RemoteReceiveData data) = 0; };
} }
