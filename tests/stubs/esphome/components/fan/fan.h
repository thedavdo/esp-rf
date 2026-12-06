#pragma once
#include "esphome/core/helpers.h"
namespace esphome { namespace fan {
enum class FanDirection { FORWARD = 0, REVERSE = 1 };
class FanTraits { public: FanTraits() = default; FanTraits(bool o, bool s, bool d, int c) : osc(o), spd(s), dir(d), count(c) {} bool osc{false}, spd{false}, dir{false}; int count{0}; };
class Fan;
class FanCall { public: explicit FanCall(Fan &p) : parent_(p) {} FanCall &set_state(bool s) { state_ = s; return *this; } FanCall &set_speed(int s) { speed_ = s; return *this; } FanCall &set_direction(FanDirection d) { direction_ = d; return *this; }
  optional<bool> get_state() const { return state_; } optional<int> get_speed() const { return speed_; } optional<FanDirection> get_direction() const { return direction_; } void perform();
 protected: Fan &parent_; optional<bool> state_; optional<int> speed_; optional<FanDirection> direction_; };
struct FanRestoreState { bool state; int speed; FanDirection direction; void apply(Fan &fan); };
class Fan { public: virtual ~Fan() {} bool state{false}; int speed{0}; FanDirection direction{FanDirection::FORWARD}; int publishes{0};
  FanCall turn_on() { return FanCall(*this).set_state(true); } FanCall turn_off() { return FanCall(*this).set_state(false); } FanCall make_call() { return FanCall(*this); }
  void publish_state() { publishes++; } virtual FanTraits get_traits() = 0;
 protected: friend class FanCall; virtual void control(const FanCall &call) = 0; optional<FanRestoreState> restore_state_() { return {}; } };
inline void FanCall::perform() { parent_.control(*this); }
inline void FanRestoreState::apply(Fan &fan) { fan.state = state; fan.speed = speed; fan.direction = direction; fan.publish_state(); }
} }
