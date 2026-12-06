#pragma once
#include "light_output.h"
#include "esphome/core/helpers.h"
namespace esphome { namespace light {
class LightColorValues { public: bool is_on() const { return state_; } float get_brightness() const { return brightness_; } float get_color_temperature() const { return ct_; } bool state_{false}; float brightness_{1.0f}; float ct_{0.0f}; };
class LightCall { public: explicit LightCall(LightState *p) : parent_(p) {} LightCall &set_state(bool s) { state_ = s; return *this; } LightCall &set_brightness(float b) { brightness_ = b; return *this; } LightCall &set_color_temperature(float c) { ct_ = c; return *this; } LightCall &set_transition_length(uint32_t) { return *this; } void perform();
 protected: LightState *parent_; optional<bool> state_; optional<float> brightness_; optional<float> ct_; };
class LightState { public: explicit LightState(LightOutput *o) : output_(o) { o->setup_state(this); } LightCall make_call() { return LightCall(this); } LightCall turn_on() { return LightCall(this).set_state(true); } LightCall turn_off() { return LightCall(this).set_state(false); } LightColorValues remote_values; LightColorValues current_values; LightOutput *output_; int performs{0}; };
inline void LightCall::perform() { if (state_) parent_->remote_values.state_ = *state_; if (brightness_) parent_->remote_values.brightness_ = *brightness_; if (ct_) parent_->remote_values.ct_ = *ct_; parent_->current_values = parent_->remote_values; parent_->performs++; parent_->output_->write_state(parent_); }
} }
