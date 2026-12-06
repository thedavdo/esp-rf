// Protocol tests: frames built here are compared with frames captured from
// the real remotes on 2026-12-05 and 2026-12-06.
#include "../components/dav_rf/protocol.h"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace esphome::dav_rf;
typedef std::vector<int32_t> V;

static int fails = 0;
static void chk(const char *name, bool cond) {
  printf("%-56s %s\n", name, cond ? "ok" : "FAIL");
  if (!cond) fails++;
}

// A tree frame as the receiver reports it (timings from a live log).
static V rx_tree(uint8_t cmd) {
  const uint8_t f[4] = {0x80, 0x7F, cmd, (uint8_t) ~cmd};
  V v{-5405};
  for (int i = 0; i < 32; i++) {
    v.push_back(810);
    v.push_back(((f[i / 8] >> (7 - i % 8)) & 1) ? -1690 : -610);
  }
  v.push_back(810);
  v.push_back(-6000);
  return v;
}

// A fan frame as the receiver reports it, with the trailing sync pulse.
static V rx_fan(uint8_t cmd, uint8_t ctr) {
  V v{-1069};
  V f = fan_frame(cmd, ctr);
  v.insert(v.end(), f.begin(), f.end());
  v.push_back(-696);
  v.push_back(6000);
  return v;
}

int main() {
  uint8_t c = 0, k = 0;
  bool ok;

  // ---- fan: build ----
  V t = fan_frame(SPEED_1, 2);
  std::string bits;
  for (size_t i = 0; i < t.size(); i += 2) bits += t[i] > 530 ? '1' : '0';
  chk("fan frame matches capture (speed 1, counter 2)", bits == "00011000001010010000100101000010011110100");

  // ---- fan: decode a frame captured from the remote (light off) ----
  V cap_fan = {-1095, 333, -740, 335, -741, 313, -754, 714, -339, 733, -341, 341, -736, 343, -718, 335, -745,
               347,   -717, 340, -719, 736, -344, 324, -744, 741, -318, 346, -719, 343, -745, 716, -365, 312,
               -759,  336, -714, 336, -742, 338, -737, 716, -341, 325, -739, 341, -723, 740, -339, 735, -343,
               349,   -711, 748, -320, 746, -342, 720, -336, 738, -346, 319, -744, 321, -743, 747, -343, 313,
               -745,  347, -717, 341, -720, 336, -746, 721, -346, 339, -719, 337, -746, 350, -692};
  ok = fan_decode(cap_fan, c, k);
  chk("captured fan frame decodes (light off, counter 0)", ok && c == LIGHT_OFF && k == 0);
  ok = fan_decode(rx_fan(LIGHT_ON, 3), c, k);
  chk("fan frame with trailing sync pulse decodes", ok && c == LIGHT_ON && k == 3);
  int bad = 0;
  for (int cmd = 0; cmd < 64; cmd++)
    for (int ctr = 0; ctr < 4; ctr++) {
      ok = fan_decode(rx_fan(cmd, ctr), c, k);
      if (!ok || c != cmd || k != ctr) bad++;
    }
  chk("every fan command and counter round-trips", bad == 0);
  chk("counter counts down and wraps", next_ctr(2) == 1 && next_ctr(0) == 3);
  bad = 0;
  for (int s = 1; s <= 6; s++)
    if (cmd_speed(speed_cmd(s)) != s) bad++;
  chk("speed <-> command mapping", bad == 0 && cmd_speed(FAN_OFF) == 0);

  // ---- light helpers ----
  bad = 0;
  for (int l = 0; l < LIGHT_LEVELS; l++)
    if (brightness_to_level(level_to_brightness(l)) != l) bad++;
  chk("brightness <-> level mapping", bad == 0 && brightness_to_level(0.5f) == 4 && brightness_to_level(0.01f) == 0);
  bad = 0;
  for (int p = 0; p < 3; p++)
    if (kelvin_to_preset(1e6f / preset_mireds(p)) != p || cmd_preset(PRESET_CMDS[p]) != p) bad++;
  chk("color preset mapping", bad == 0 && cmd_preset(LIGHT_ON) == -1);

  // ---- tree: build ----
  V tr = tree_frame(TREE_CLEAR_TWINKLE);
  std::string tb;
  for (size_t i = 10; i < 10 + 64; i += 2) tb += tr[i + 1] < -1000 ? '1' : '0';
  chk("tree frame matches capture (clear twinkle)", tb == "10000000011111111110111000010001");

  // ---- tree: decode ----
  V cap_tree = {-5354, 912, -1593, 893, -544, 902, -541, 900, -541, 898, -535, 913, -542, 896, -523, 932, -527,
                923,   -516, 926, -1588, 917, -1576, 924, -1597, 890, -1595, 916, -1597, 908, -1594, 911, -1598,
                908,   -1596, 913, -1602, 898, -1598, 897, -555, 891, -1600, 900, -1600, 926, -1574, 927, -540,
                899,   -520, 908, -545, 915, -524, 902, -1601, 901, -538, 903, -541, 921, -513, 913, -1592, 923};
  c = 0;
  ok = tree_decode(cap_tree, c);
  chk("captured tree frame decodes (clear twinkle)", ok && c == TREE_CLEAR_TWINKLE);
  c = 0;
  ok = tree_decode(rx_tree(TREE_POWER), c);
  chk("tree frame at live timings decodes", ok && c == TREE_POWER);

  V a = rx_tree(TREE_POWER), g;
  bool done = false;
  for (int32_t v : a) {
    if (!done && v == -1690) {
      g.insert(g.end(), {-700, 275, -715});
      done = true;
    } else {
      g.push_back(v);
    }
  }
  c = 0;
  ok = tree_decode(g, c);
  chk("tree frame with a noise pulse inside a gap", ok && c == TREE_POWER);

  V weak = rx_tree(TREE_POWER);
  weak[1 + 2 * 20] = 470;
  c = 0;
  ok = tree_decode(weak, c);
  chk("tree frame with one weak (470 us) pulse decodes", ok && c == TREE_POWER);

  V d = a;
  d.erase(d.begin() + 1, d.begin() + 15);
  d.insert(d.begin() + 1, {500, -6281});
  c = 0;
  ok = tree_decode(d, c);
  chk("tree frame with damaged start still decodes", ok && c == TREE_POWER);

  V d2 = rx_tree(TREE_COMBO);
  d2.erase(d2.begin(), d2.begin() + 33);
  c = 0;
  ok = tree_decode(d2, c);
  chk("tree frame with only its last two bytes", ok && c == TREE_COMBO);

  V d3 = rx_tree(TREE_POWER);
  d3[1 + 2 * 20] = -5000;
  chk("dropout inside the command byte is rejected", !tree_decode(d3, c));
  V d4 = rx_tree(TREE_POWER);
  d4[1 + 2 * 30 + 1] = -1690;
  chk("flipped bit in the check byte is rejected", !tree_decode(d4, c));

  // ---- the two remotes must never be mistaken for each other ----
  int cross = 0;
  for (int cmd = 0; cmd < 64; cmd++)
    for (int ctr = 0; ctr < 4; ctr++)
      if (tree_decode(rx_fan(cmd, ctr), c)) cross++;
  chk("no fan frame decodes as a tree command", cross == 0);
  cross = 0;
  for (int i = 0x11; i <= 0xFF; i += 0x11)
    if (fan_decode(rx_tree(i), c, k)) cross++;
  chk("no tree frame decodes as a fan command", cross == 0);

  // ---- random noise must not produce commands ----
  srand(7);
  int falsepos = 0;
  for (int it = 0; it < 100000; it++) {
    V r;
    int len = 40 + rand() % 50;
    for (int i = 0; i < len; i++) {
      int v = 200 + rand() % 2000;
      r.push_back(i % 2 ? -v : v);
    }
    r.push_back(-6000);
    if (tree_decode(r, c) || fan_decode(r, c, k)) falsepos++;
  }
  chk("100,000 random noise bursts decode as nothing", falsepos == 0);

  printf("\n%s\n", fails ? "PROTOCOL TESTS FAILED" : "all protocol tests passed");
  return fails;
}
