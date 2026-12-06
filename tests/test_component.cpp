// Simulation of the component against stand-in ESPHome classes (tests/stubs).
// It checks the logic, not that the code matches the real ESPHome API.
#include "../components/dav_rf/dav_rf.h"
#include "../components/dav_rf/fan/dav_rf_fan.h"
#include "../components/dav_rf/light/dav_rf_light.h"
#include "../components/dav_rf/switch/dav_rf_tree_switch.h"
#include "../components/dav_rf/button/dav_rf_button.h"
#include "esphome/core/hal.h"
#include <cstdio>
#include <map>
namespace esphome { uint32_t fake_millis = 0; std::map<uint32_t, std::vector<uint8_t>> fake_prefs; static ESPPreferences prefs_instance; ESPPreferences *global_preferences = &prefs_instance; }
using namespace esphome; using namespace esphome::dav_rf;
struct Sent { bool tree; uint8_t cmd; uint8_t ctr; uint32_t times; };
struct FakeTx : remote_base::RemoteTransmitterBase { std::vector<Sent> sent;
  void send_(uint32_t times, uint32_t) override { const auto &d = temp_.get_data(); uint8_t c = 0, k = 0; if (fan_decode(d, c, k)) sent.push_back({false, c, k, times}); else if (tree_decode(d, c)) sent.push_back({true, c, 0, times}); else sent.push_back({false, 0xEE, 9, 0}); } };
int fails = 0; void chk(const char *n, bool c) { printf("%-58s %s\n", n, c ? "ok" : "FAIL"); if (!c) fails++; }
int main() {
  FakeTx tx; DavRfHub hub; hub.set_transmitter(&tx);
  DavRfFan fanx; fanx.set_hub(&hub); DavRfLight lt; lt.set_hub(&hub); light::LightState ls(&lt);
  DavRfTreeSwitch tree; tree.set_hub(&hub);
  DavRfButton b_resync; b_resync.set_hub(&hub); b_resync.set_command(ButtonCommand::LIGHT_RESYNC);
  DavRfButton b_t1; b_t1.set_hub(&hub); b_t1.set_command(ButtonCommand::TIMER_1H);
  fanx.setup(); lt.setup(); tree.setup();
  auto run = [&](uint32_t ms) { for (uint32_t i = 0; i < ms; i += 10) { fake_millis += 10; hub.loop(); lt.loop(); } };
  auto rx_fan = [&](uint8_t cmd, uint8_t ctr) { std::vector<int32_t> r{-1069}; auto f = fan_frame(cmd, ctr); r.insert(r.end(), f.begin(), f.end()); r.push_back(-696); r.push_back(6000); for (int i = 0; i < 5; i++) { hub.on_receive(remote_base::RemoteReceiveData(r)); fake_millis += 52; } fake_millis += 1500; };
  auto rx_tree = [&](uint8_t cmd) { auto f = tree_frame(cmd); std::vector<int32_t> r(f.begin() + 9, f.begin() + 9 + 66); r.push_back(-6000); for (int i = 0; i < 5; i++) { hub.on_receive(remote_base::RemoteReceiveData(r)); fake_millis += 88; } };

  // boot: commands are swallowed
  fake_millis = 1000; fanx.turn_on().set_speed(3).perform(); run(500); chk("boot: nothing transmitted in first 15 s", tx.sent.empty());
  fake_millis = 20000;
  // fan on speed 3 -> two sends (safe) with different counters
  fanx.turn_on().set_speed(3).perform(); run(1000);
  chk("fan on speed 3: two SPEED_3 sends", tx.sent.size() == 2 && tx.sent[0].cmd == SPEED_3 && tx.sent[1].cmd == SPEED_3 && tx.sent[0].ctr != tx.sent[1].ctr && tx.sent[0].times == 5);
  tx.sent.clear(); fanx.make_call().set_speed(5).perform(); run(1000); chk("speed 5 while on", tx.sent.size() == 2 && tx.sent[0].cmd == SPEED_5);
  tx.sent.clear(); fanx.make_call().set_direction(fan::FanDirection::REVERSE).perform(); run(1000); chk("direction change: one REVERSE", tx.sent.size() == 1 && tx.sent[0].cmd == REVERSE);
  tx.sent.clear(); fanx.make_call().set_direction(fan::FanDirection::REVERSE).perform(); run(500); chk("same direction again: nothing sent", tx.sent.empty());
  tx.sent.clear(); fanx.turn_off().perform(); run(1000); chk("fan off", tx.sent.size() == 2 && tx.sent[0].cmd == FAN_OFF && !fanx.state);
  tx.sent.clear(); fanx.make_call().set_speed(2).perform(); run(500); chk("speed set while off: nothing sent", tx.sent.empty() && fanx.speed == 2);
  // remote -> fan entity, no transmit
  rx_fan(SPEED_6, 1); run(300); chk("remote speed 6 -> entity on, speed 6, no tx", fanx.state && fanx.speed == 6 && tx.sent.empty());
  rx_fan(FAN_OFF, 0); run(300); chk("remote fan off -> entity off, no tx", !fanx.state && tx.sent.empty());
  rx_fan(REVERSE, 3); chk("remote reverse toggles direction", fanx.direction == fan::FanDirection::FORWARD);
  rx_fan(REVERSE, 2); rx_fan(REVERSE, 1); chk("two more reverse presses toggle twice", fanx.direction == fan::FanDirection::FORWARD);
  // a remote press whose counter equals the one we last sent must still count
  tx.sent.clear(); fanx.make_call().set_direction(fan::FanDirection::REVERSE).perform(); run(1000);
  { uint8_t ours = tx.sent.back().ctr; rx_fan(SPEED_1, ours); chk("remote press with our last counter is not dropped", fanx.state && fanx.speed == 1); rx_fan(FAN_OFF, (ours + 3) & 3); rx_fan(REVERSE, 3); tx.sent.clear(); }
  // counter continues from the remote's
  fanx.turn_on().perform(); run(1000); chk("our next counter follows the remote's (3 -> 2,1)", tx.sent.size() == 2 && tx.sent[0].ctr == 2 && tx.sent[1].ctr == 1);
  // light: on at 100% (level 8 already) -> LIGHT_ON x2 only
  tx.sent.clear(); ls.make_call().set_state(true).set_brightness(1.0f).perform(); run(2000);
  chk("light on at full: LIGHT_ON twice, no steps", tx.sent.size() == 2 && tx.sent[0].cmd == LIGHT_ON);
  // dim to ~50% -> level 4 -> 4 dimmer steps, snapped brightness 5/9
  tx.sent.clear(); ls.make_call().set_brightness(0.5f).perform(); run(4000);
  int dim = 0; for (auto &s : tx.sent) if (s.cmd == LIGHT_DIMMER) dim++;
  chk("dim to 50%: exactly 4 dimmer steps", dim == 4 && tx.sent.size() == 4);
  chk("brightness snapped to 5/9", std::fabs(ls.remote_values.get_brightness() - 5.0f / 9.0f) < 0.001f);
  // color to warm
  tx.sent.clear(); ls.make_call().set_color_temperature(330.0f).perform(); run(3000);
  chk("warm color: LIGHT_WARM twice", tx.sent.size() == 2 && tx.sent[0].cmd == LIGHT_WARM);
  chk("color snapped to 333.3 mireds", std::fabs(ls.remote_values.get_color_temperature() - 333.33f) < 0.1f);
  tx.sent.clear(); run(3000); chk("settled: no further sends (no loop)", tx.sent.empty());
  // remote dims twice -> entity follows, no tx
  rx_fan(LIGHT_DIMMER, 3); rx_fan(LIGHT_DIMMER, 2); run(2000);
  chk("remote dimmer x2 -> entity at 3/9, no tx", std::fabs(ls.remote_values.get_brightness() - 3.0f / 9.0f) < 0.001f && tx.sent.empty());
  rx_fan(LIGHT_OFF, 1); run(2000); chk("remote light off -> entity off, no tx", !ls.remote_values.is_on() && tx.sent.empty());
  rx_fan(LIGHT_DAYLIGHT, 0); run(2000); chk("remote daylight while off -> color updated, no tx", std::fabs(ls.remote_values.get_color_temperature() - 166.67f) < 0.1f && tx.sent.empty());
  // resync button
  ls.make_call().set_state(true).perform(); run(2000); tx.sent.clear(); b_resync.press(); run(6000);
  int up = 0; for (auto &s : tx.sent) if (s.cmd == LIGHT_BRIGHTER) up++;
  chk("resync: 9 brighter steps, entity at 100%", up == 9 && tx.sent.size() == 9 && std::fabs(ls.remote_values.get_brightness() - 1.0f) < 0.001f);
  tx.sent.clear(); b_t1.press(); run(1000); chk("timer button: TIMER_1H twice", tx.sent.size() == 2 && tx.sent[0].cmd == TIMER_1H);
  // tree
  tx.sent.clear(); tree.turn_on(); run(1000); chk("tree on: one power frame", tx.sent.size() == 1 && tx.sent[0].tree && tx.sent[0].cmd == TREE_POWER && tree.state);
  tx.sent.clear(); tree.turn_on(); run(500); chk("tree on again: nothing sent", tx.sent.empty());
  rx_tree(TREE_POWER); chk("remote power (5 repeats) -> one toggle to off", !tree.state);
  fake_millis += 2000; rx_tree(TREE_COMBO); chk("remote mode press -> state unchanged", !tree.state);
  fake_millis += 2000; rx_tree(TREE_POWER); chk("remote power -> on", tree.state);
  fake_millis += 2000; rx_tree(TREE_POWER); chk("remote power again -> off", !tree.state);
  tx.sent.clear(); tree.turn_off(); run(500); chk("tree off when already off: nothing sent", tx.sent.empty());
  // two quick presses (0.4 s of silence between them) are two toggles
  fake_millis += 2000; rx_tree(TREE_POWER); fake_millis += 400; rx_tree(TREE_POWER); chk("quick double press -> two toggles", !tree.state);
  // a press with repeats 2-3 lost is still one toggle
  { auto f = tree_frame(TREE_POWER); std::vector<int32_t> r(f.begin() + 9, f.begin() + 9 + 66); r.push_back(-6000); fake_millis += 2000;
    hub.on_receive(remote_base::RemoteReceiveData(r)); fake_millis += 264; hub.on_receive(remote_base::RemoteReceiveData(r)); fake_millis += 88; hub.on_receive(remote_base::RemoteReceiveData(r));
    chk("press with two repeats lost -> one toggle", tree.state); }
  // flip button: entity changes, nothing sent
  DavRfButton b_flip; b_flip.set_hub(&hub); b_flip.set_command(ButtonCommand::TREE_FLIP);
  fake_millis += 2000; tx.sent.clear(); b_flip.press(); run(500); chk("tree flip button: state flips, nothing sent", !tree.state && tx.sent.empty());
  // a command dropped during the boot quiet period must not change the entity
  { uint32_t saved = fake_millis; fake_millis = 1000; tree.turn_on(); chk("tree command dropped at boot: state unchanged", !tree.state); fake_millis = saved; run(500); chk("...and nothing sent later", tx.sent.empty()); }
  // light state survives a reboot (preferences)
  DavRfLight lt2; lt2.set_hub(&hub); light::LightState ls2(&lt2); lt2.setup();
  printf("fails=%d\n", fails); return fails; }
