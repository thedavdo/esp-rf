// protocol.h - radio protocols for the wurzee DY1153 ceiling fan remote and
// the Polygroup PDT-015 tree remote, decoded from captures on 2026-12-05.
//
// Pure C++ with no ESPHome dependencies, so tests/test_protocol.cpp can build
// and run it on any computer.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace esphome {
namespace dav_rf {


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
// (1) removes noise pulses, then (2) accepts a frame at four confidence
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

// The lower bound equals the noise threshold in tree_clean(), so a weak pulse
// is either merged away as noise or accepted, never kept and then rejected.
inline bool tree_mark_ok(int32_t v) { return v >= 450 && v <= 1400; }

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

// --- tree receive, level 4: fit against the expected frame ---
// Live logs show how weak frames are damaged: pulses lose their start or end,
// or vanish, while everything that does arrive stays at the right time. So
// instead of reading bits one by one, lay out where every pulse of a frame
// "80 7F cmd ~cmd" would be for each command the remote can send, and accept
// the one command whose layout explains all the pulses received.

static const int32_t TREE_T_MARK = 850;   // pulse length as received
static const int32_t TREE_T_ZERO = 1440;  // pulse start to pulse start, bit 0
static const int32_t TREE_T_ONE = 2500;   // pulse start to pulse start, bit 1
static const int32_t TREE_T_TOL = 250;    // how far a pulse may be off its slot
static const int32_t TREE_T_FULL = 760;   // a pulse this long arrived whole
static const int32_t TREE_T_LONG = 1100;  // longer than this is not a tree pulse
static const int32_t TREE_T_QUIET = 4000; // silence required around a frame
static const int TREE_SLOTS = 33;         // 32 bits + stop pulse
static const int TREE_MIN_HITS = 20;      // slots that must contain a pulse
static const int TREE_MIN_CMD_HITS = 10;  // ... of which in cmd/~cmd/stop (17)
static const int TREE_MIN_HEAD_HITS = 9;  // "80 7F" slots (17) needed to try a position
static const int TREE_MIN_WHOLE = 8;      // whole pulses needed to try at all
static const size_t TREE_MAX_PULSES = 64;

struct TreePulse {
  int32_t start;
  int32_t end;
};

// Start time of each pulse slot, relative to the first, for a given command.
inline void tree_slots(uint8_t cmd, int32_t *rel) {
  const uint8_t f[4] = {0x80, 0x7F, cmd, (uint8_t) ~cmd};
  int32_t t = 0;
  for (int k = 0; k < TREE_SLOTS; k++) {
    rel[k] = t;
    if (k < 32) t += ((f[k / 8] >> (7 - (k % 8))) & 1) ? TREE_T_ONE : TREE_T_ZERO;
  }
}

// Check slots first..last against the pulses, assuming slot `anchor` starts
// at `anchor_start`. Returns the number of slots that contain a pulse
// (cmd_hits: those from slot 16 on). With `strict`, returns -1 if any pulse
// in or near the frame lies outside every slot.
inline int tree_fit(const std::vector<TreePulse> &p, const int32_t *rel, int first, int last, int anchor,
                    int32_t anchor_start, bool strict, int *cmd_hits) {
  const size_t n = p.size();
  bool claimed[TREE_MAX_PULSES] = {false};
  const int32_t base = anchor_start - rel[anchor];
  int hits = 0;
  int tail = 0;
  int32_t e_first = base + rel[first];
  int32_t e_last = base + rel[last];
  // Walk away from the anchor in both directions. Each whole pulse found
  // re-aligns the layout, so small clock differences cannot add up.
  for (int dir = 1; dir >= -1; dir -= 2) {
    int32_t off = 0;
    for (int k = (dir > 0 ? anchor : anchor - 1); k >= first && k <= last; k += dir) {
      const int32_t e = base + rel[k] + off;
      bool hit = false;
      int32_t shift = 0;
      // Pulses are in time order: skip to the first one inside the slot.
      size_t lo = 0, hi = n;
      while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        if (p[mid].start < e - TREE_T_TOL) lo = mid + 1;
        else hi = mid;
      }
      for (size_t q = lo; q < n && p[q].start <= e + TREE_T_MARK + TREE_T_TOL; q++) {
        if (p[q].end > e + TREE_T_MARK + TREE_T_TOL) continue;
        claimed[q] = true;
        hit = true;
        if (p[q].end - p[q].start >= TREE_T_FULL) shift = p[q].start - e;
      }
      off += shift;
      if (hit) {
        hits++;
        if (k >= 16) tail++;
      }
      if (k == first) e_first = e;
      if (k == last) e_last = e;
    }
  }
  if (cmd_hits != nullptr) *cmd_hits = tail;
  if (strict) {
    for (size_t q = 0; q < n; q++) {
      if (claimed[q]) continue;
      if (p[q].end > e_first - TREE_T_QUIET && p[q].start < e_last + TREE_T_MARK + TREE_T_QUIET) return -1;
    }
  }
  return hits;
}

inline bool tree_match(const std::vector<int32_t> &raw, uint8_t &cmd) {
  // Pulses with their position in time. Only the last 64 are looked at.
  std::vector<TreePulse> p;
  int32_t t = 0;
  for (int32_t v : raw) {
    if (v > 0) p.push_back({t, t + v});
    t += v > 0 ? v : -v;
  }
  if (p.size() > TREE_MAX_PULSES) p.erase(p.begin(), p.end() - TREE_MAX_PULSES);
  const size_t n = p.size();
  if (n < (size_t) TREE_MIN_HITS) return false;
  auto whole = [&](size_t i) {
    const int32_t len = p[i].end - p[i].start;
    return len >= TREE_T_FULL && len <= TREE_T_LONG;
  };
  int n_whole = 0;
  for (size_t i = 0; i < n; i++)
    if (whole(i)) n_whole++;
  if (n_whole < TREE_MIN_WHOLE) return false;

  int32_t rel[TREE_SLOTS];
  int32_t tried[40];
  size_t n_tried = 0;
  int found = -1;

  // Try a layout position; returns false if two commands fit (ambiguous).
  auto try_all = [&](int anchor, int32_t anchor_start) -> bool {
    for (int c = 0x11; c <= 0xFF; c += 0x11) {
      tree_slots((uint8_t) c, rel);
      int cmd_hits = 0;
      const int hits = tree_fit(p, rel, 0, TREE_SLOTS - 1, anchor, anchor_start, true, &cmd_hits);
      if (hits < TREE_MIN_HITS || cmd_hits < TREE_MIN_CMD_HITS) continue;
      if (found >= 0 && found != c) return false;
      found = c;
    }
    return true;
  };

  for (size_t i = 0; i < n; i++) {
    if (!whole(i)) continue;
    // This whole pulse as one of the 17 pulses of "80 7F" (same layout for
    // every command) ...
    tree_slots(0xFF, rel);
    for (int j = 0; j <= 16; j++) {
      const int32_t base = p[i].start - rel[j];
      bool seen = false;
      for (size_t s = 0; s < n_tried; s++)
        if (base - tried[s] > -60 && base - tried[s] < 60) seen = true;
      if (seen) continue;
      if (tree_fit(p, rel, 0, 16, j, p[i].start, false, nullptr) < TREE_MIN_HEAD_HITS) continue;
      if (n_tried < 40) tried[n_tried++] = base;
      if (!try_all(j, p[i].start)) return false;
      tree_slots(0xFF, rel);
    }
    // ... or as the stop pulse, which is followed by silence.
    if (i + 1 == n || p[i + 1].start - p[i].end >= TREE_T_QUIET) {
      if (!try_all(TREE_SLOTS - 1, p[i].start)) return false;
    }
  }
  if (found < 0) return false;
  cmd = (uint8_t) found;
  return true;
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
    // Level 2: last three bytes: 0x7F cmd ~cmd. The command must be one the
    // remote can send: a frame that lost its stop pulse and one early pulse
    // lines up one bit off and would otherwise pass as a made-up command.
    if (i >= 48 && tree_bytes(t, i - 48, 3, f) && f[0] == 0x7F &&
        (uint8_t) (f[1] ^ f[2]) == 0xFF && tree_cmd_known(f[1])) {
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

  // Level 4: pulses are missing or cut short, but the rest fits one command.
  return tree_match(raw, cmd);
}

}  // namespace dav_rf
}  // namespace esphome
