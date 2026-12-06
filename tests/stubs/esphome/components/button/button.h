#pragma once
namespace esphome { namespace button { class Button { public: virtual ~Button() {} void press() { press_action(); } protected: virtual void press_action() = 0; }; } }
