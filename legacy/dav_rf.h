// dav_rf.h - radio protocols for the wurzee DY1153 ceiling fan remote and
// the Polygroup PDT-015 tree remote. Decoded from captures on 2026-12-05.
//
// Place this file in the same folder as dav-rf-bridge.yaml.
#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace davrf {

// ---------------------------------------------------------------- fan ----
// Frame: 40 bits, most significant bit first, then one short stop pulse.
//   byte 0-2  remote ID
//   byte 3    command (6 bits) << 2 | counter (2 bits)
//   byte 4    XOR of bytes 0-3
// The counter counts down by one on every button press.
// Bit 0 = 340 us on, 735 us off.  Bit 1 = 735 us on, 340 us off.

static const uint8_t FAN_ID[3] = {0x18, 0x29, 0x09};

enum FanCmd : uint8_t {
  FAN_OFF = 0x04,
  TIMER_6H = 0x05,
  TIMER_3H = 0x06,
  TIMER_1H = 0x07,
  SPEED_4 = 0x08,
  LIGHT_DIMMER = 0x0A,
  SNOOZE = 0x0C,
  SPEED_1 = 0x10,
  REVERSE = 0x14,
  LIGHT_NEUTRAL = 0x19,
  LIGHT_WARM = 0x1B,
  LIGHT_BRIGHTER = 0x1C,
  LIGHT_ON = 0x1F,
  SPEED_5 = 0x20,
  LIGHT_DAYLIGHT = 0x21,
  SPEED_6 = 0x23,
  SPEED_3 = 0x27,
  SPEED_2 = 0x2B,
  LIGHT_OFF = 0x2F,
};

static const uint8_t SPEED_CMDS[6] = {SPEED_1, SPEED_2, SPEED_3,
                                      SPEED_4, SPEED_5, SPEED_6};

// Command for fan speed 1-6 (out-of-range values are clamped).
inline uint8_t speed_cmd(int speed) {
  if (speed < 1) speed = 1;
  if (speed > 6) speed = 6;
  return SPEED_CMDS[speed - 1];
}

// Fan speed 1-6 for a command, or 0 if the command is not a speed.
inline int cmd_speed(uint8_t cmd) {
  for (int i = 0; i < 6; i++)
    if (SPEED_CMDS[i] == cmd) return i + 1;
  return 0;
}

// Next counter value after `ctr` (counts down, wraps 0 -> 3).
inline uint8_t next_ctr(uint8_t ctr) { return (ctr + 3) & 3; }

// Pulse timings for one fan frame.
inline std::vector<int32_t> fan_frame(uint8_t cmd, uint8_t ctr) {
  const uint8_t b3 = (uint8_t) ((cmd << 2) | (ctr & 3));
  const uint8_t f[5] = {FAN_ID[0], FAN_ID[1], FAN_ID[2], b3,
                        (uint8_t) (FAN_ID[0] ^ FAN_ID[1] ^ FAN_ID[2] ^ b3)};
  std::vector<int32_t> t;
  t.reserve(81);
  for (int i = 0; i < 40; i++) {
    const bool one = (f[i / 8] >> (7 - (i % 8))) & 1;
    t.push_back(one ? 735 : 340);
    t.push_back(one ? -340 : -735);
  }
  t.push_back(340);
  return t;
}

// Decode received pulse timings. Returns true and fills cmd/ctr when a valid
// frame from this fan's remote is found anywhere in the timings. The remote
// sends a long sync pulse between repeats, which the receiver reports as an
// extra value before or after the frame, so the frame is searched for.
inline bool fan_decode(const std::vector<int32_t> &raw, uint8_t &cmd,
                       uint8_t &ctr) {
  const size_t n = raw.size();
  for (size_t start = 0; start + 81 <= n; start++) {
    if (raw[start] <= 0) continue;
    uint8_t f[5] = {0, 0, 0, 0, 0};
    bool ok = true;
    for (int i = 0; i < 40 && ok; i++) {
      const int32_t mark = raw[start + 2 * i];
      const int32_t space = -raw[start + 2 * i + 1];
      if (mark < 200 || mark > 1000 || space < 200 || space > 1000) ok = false;
      else if (mark > 530) f[i / 8] |= (uint8_t) (1 << (7 - (i % 8)));
    }
    if (!ok) continue;
    const int32_t stop = raw[start + 80];
    if (stop < 200 || stop > 1000) continue;
    if (f[0] != FAN_ID[0] || f[1] != FAN_ID[1] || f[2] != FAN_ID[2]) continue;
    if ((uint8_t) (f[0] ^ f[1] ^ f[2] ^ f[3]) != f[4]) continue;
    cmd = f[3] >> 2;
    ctr = f[3] & 3;
    return true;
  }
  return false;
}

// -------------------------------------------------------------- light ----
// Brightness: the remote steps through 9 levels (8 presses end to end).
// Level 0 is the dimmest, level 8 the brightest.
static const int LIGHT_LEVELS = 9;

inline int brightness_to_level(float b) {
  int level = (int) lroundf(b * LIGHT_LEVELS) - 1;
  if (level < 0) level = 0;
  if (level > LIGHT_LEVELS - 1) level = LIGHT_LEVELS - 1;
  return level;
}

inline float level_to_brightness(int level) {
  return (float) (level + 1) / (float) LIGHT_LEVELS;
}

// Color presets: 0 = warm, 1 = neutral, 2 = daylight.
static const float PRESET_KELVIN[3] = {3000.0f, 4000.0f, 6000.0f};
static const uint8_t PRESET_CMDS[3] = {LIGHT_WARM, LIGHT_NEUTRAL,
                                       LIGHT_DAYLIGHT};

inline int kelvin_to_preset(float kelvin) {
  if (kelvin < 3500.0f) return 0;
  if (kelvin < 5000.0f) return 1;
  return 2;
}

inline float preset_mireds(int preset) {
  return 1000000.0f / PRESET_KELVIN[preset];
}

// Preset 0-2 for a command, or -1 if the command is not a color preset.
inline int cmd_preset(uint8_t cmd) {
  for (int i = 0; i < 3; i++)
    if (PRESET_CMDS[i] == cmd) return i;
  return -1;
}

// --------------------------------------------------------------- tree ----
// Frame: 0x80 0x7F command ~command, NEC-style.
//   wake-up pulses, then five times: leader pulse, 5.34 ms gap, 32 bits
//   (900 us pulse + 530 us gap = 0, 900 us pulse + 1600 us gap = 1), stop pulse.

enum TreeCmd : uint8_t {
  TREE_BRIGHTNESS = 0x11,
  TREE_SLOW_BLINK = 0x22,
  TREE_ALTERNATE = 0x44,
  TREE_COLOR_STEADY = 0x55,
  TREE_CLEAR_STEADY = 0x66,
  TREE_COMBO = 0x77,
  TREE_BOTH_FADE = 0x88,
  TREE_COLOR_FADE = 0x99,
  TREE_CLEAR_FADE = 0xAA,
  TREE_TIMER = 0xBB,
  TREE_FAST_BLINK = 0xCC,
  TREE_COLOR_TWINKLE = 0xDD,
  TREE_CLEAR_TWINKLE = 0xEE,
  TREE_POWER = 0xFF,
};

inline std::vector<int32_t> tree_frame(uint8_t cmd) {
  const uint8_t f[4] = {0x80, 0x7F, cmd, (uint8_t) ~cmd};
  std::vector<int32_t> t;
  for (int i = 0; i < 4; i++) {
    t.push_back(1000);
    t.push_back(i < 3 ? -1000 : -2000);
  }
  for (int r = 0; r < 5; r++) {
    t.push_back(9000);  // leader; length estimated, confirmed working
    t.push_back(-5340);
    for (int i = 0; i < 32; i++) {
      const bool one = (f[i / 8] >> (7 - (i % 8))) & 1;
      t.push_back(900);
      t.push_back(one ? -1600 : -530);
    }
    t.push_back(900);
    if (r < 4) t.push_back(-9000);
  }
  return t;
}

// --- tree receive ---
// The tree remote is weak, so its frames often arrive damaged: short noise
// pulses split the gaps, and parts of a frame drop out. Decoding therefore
// (1) removes noise pulses, then (2) accepts a frame at three confidence
// levels, strongest first.

// Remove noise: a real tree pulse is about 800-900 us, so anything shorter
// than 450 us is treated as part of the surrounding gap.
inline std::vector<int32_t> tree_clean(const std::vector<int32_t> &raw) {
  std::vector<int32_t> out;
  out.reserve(raw.size());
  for (int32_t v : raw) {
    if (v == 0) continue;
    if (v > 0 && v < 450) v = -v;
    if (!out.empty() && ((out.back() > 0) == (v > 0))) out.back() += v;
    else out.push_back(v);
  }
  return out;
}

inline bool tree_mark_ok(int32_t v) { return v >= 500 && v <= 1400; }

// Read `count` bytes of pulse+gap pairs starting at t[first].
inline bool tree_bytes(const std::vector<int32_t> &t, size_t first, int count,
                       uint8_t *out) {
  for (int b = 0; b < count; b++) out[b] = 0;
  for (int bit = 0; bit < count * 8; bit++) {
    const int32_t mark = t[first + 2 * bit];
    const int32_t space = -t[first + 2 * bit + 1];
    if (!tree_mark_ok(mark)) return false;
    if (space < 250 || space > 2200) return false;
    if (space > 1050) out[bit / 8] |= (uint8_t) (1 << (7 - (bit % 8)));
  }
  return true;
}

// Every command on this remote has two equal digits (0x11 ... 0xFF).
inline bool tree_cmd_known(uint8_t cmd) {
  return cmd != 0 && (cmd >> 4) == (cmd & 0x0F);
}

// Decode received pulse timings. Returns true and fills cmd when a tree
// remote frame is found.
inline bool tree_decode(const std::vector<int32_t> &raw, uint8_t &cmd) {
  const std::vector<int32_t> t = tree_clean(raw);
  const size_t n = t.size();
  uint8_t f[4];

  // Level 1: a complete frame anywhere: 0x80 0x7F cmd ~cmd, then stop pulse.
  for (size_t start = 0; start + 65 <= n; start++) {
    if (t[start] <= 0) continue;
    if (!tree_bytes(t, start, 4, f)) continue;
    if (!tree_mark_ok(t[start + 64])) continue;
    if (f[0] != 0x80 || f[1] != 0x7F) continue;
    if ((uint8_t) (f[2] ^ f[3]) != 0xFF) continue;
    cmd = f[2];
    return true;
  }

  // Levels 2 and 3: the start of the frame is damaged, but its end is
  // intact. Work backwards from a stop pulse (a pulse followed by a long
  // gap, or the last value received).
  for (size_t i = 32; i < n; i++) {
    if (!tree_mark_ok(t[i])) continue;
    if (i + 1 < n && -t[i + 1] < 4000) continue;
    // Level 2: last three bytes: 0x7F cmd ~cmd.
    if (i >= 48 && tree_bytes(t, i - 48, 3, f) && f[0] == 0x7F &&
        (uint8_t) (f[1] ^ f[2]) == 0xFF) {
      cmd = f[1];
      return true;
    }
    // Level 3: last two bytes: cmd ~cmd, and cmd is one the remote can send.
    if (tree_bytes(t, i - 32, 2, f) && (uint8_t) (f[0] ^ f[1]) == 0xFF &&
        tree_cmd_known(f[0])) {
      cmd = f[0];
      return true;
    }
  }
  return false;
}

// Light modes, in the order shown in the selector. Keep the names in step
// with the options list of the "Tree" select in the YAML (which adds "Off").
static const int TREE_MODE_COUNT = 11;
static const char *const TREE_MODE_NAMES[TREE_MODE_COUNT] = {
    "Combo",       "Clear Steady", "Color Steady",     "Clear Twinkle",
    "Color Twinkle", "Clear Fade", "Color Fade",       "Clear/Color Fade",
    "Clear/Color Alt", "Fast Blink", "Slow Blink"};
static const uint8_t TREE_MODE_CMDS[TREE_MODE_COUNT] = {
    TREE_COMBO,         TREE_CLEAR_STEADY, TREE_COLOR_STEADY, TREE_CLEAR_TWINKLE,
    TREE_COLOR_TWINKLE, TREE_CLEAR_FADE,   TREE_COLOR_FADE,   TREE_BOTH_FADE,
    TREE_ALTERNATE,     TREE_FAST_BLINK,   TREE_SLOW_BLINK};

// Position of a mode name in the tables above, or -1 (for example "Off").
inline int tree_mode_index(const std::string &name) {
  for (int i = 0; i < TREE_MODE_COUNT; i++)
    if (name == TREE_MODE_NAMES[i]) return i;
  return -1;
}

// Position of a mode command in the tables above, or -1 if not a mode.
inline int tree_cmd_index(uint8_t cmd) {
  for (int i = 0; i < TREE_MODE_COUNT; i++)
    if (TREE_MODE_CMDS[i] == cmd) return i;
  return -1;
}

// Command for a mode name, or -1 if the name is unknown.
inline int tree_mode_cmd(const std::string &name) {
  for (int i = 0; i < TREE_MODE_COUNT; i++)
    if (name == TREE_MODE_NAMES[i]) return TREE_MODE_CMDS[i];
  return -1;
}

// Mode name for a command, or nullptr if the command is not a mode.
inline const char *tree_mode_name(uint8_t cmd) {
  for (int i = 0; i < TREE_MODE_COUNT; i++)
    if (TREE_MODE_CMDS[i] == cmd) return TREE_MODE_NAMES[i];
  return nullptr;
}

}  // namespace davrf
