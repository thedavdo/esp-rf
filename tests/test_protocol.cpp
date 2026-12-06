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

// Weak frames from the live log of 2026-12-06 18:50 that the bit-by-bit
// decoder could not read: pulses are cut short or missing. All are power presses.
static const std::vector<V> LOGGED = {
{6055,-1702,1151,-5379,826,-1652,850,-576,851,-600,851,-575,851,-601,300,-1626,326,-600,826,-625,826,-601,850,-1652,826,-1651,851,-1651,826,-1651,826,-2002,500,-1677,825,-1652,851,-1651,826,-1676,826,-1651,851,-1652,325,-2177,826,-1651,851,-1626,826,-2302,225,-601,825,-601,851,-600,851,-575,826,-2077,776,-625,826,-600,826,-6000},
{2227,-2127,4529,-5380,825,-1677,851,-575,776,-2102,825,-601,826,-600,851,-575,851,-626,225,-1201,300,-2177,851,-1626,851,-4154,825,-1652,851,-1651,600,-1902,801,-1651,876,-1626,851,-4129,876,-1601,876,-4128,851,-1627,875,-576,851,-575,826,-625,851,-551,900,-551,876,-550,876,-550,876,-576,225,-6000},
{-5355,900,-1602,876,-600,851,-550,901,-551,900,-526,901,-550,901,-550,826,-651,850,-551,901,-1601,876,-1626,826,-1677,875,-1627,876,-1601,901,-1651,851,-1626,876,-1627,875,-4129,876,-1626,876,-1626,776,-1726,876,-1602,900,-1602,901,-600,200,-1201,876,-551,900,-551,876,-550,901,-550,876,-576,225,-1201,876,-6000},
{5154,-1326,2477,-5956,275,-1651,876,-576,875,-551,876,-575,626,-1276,400,-601,850,-576,876,-575,876,-551,875,-4129,876,-1626,876,-4153,851,-1652,850,-1652,625,-1902,826,-1651,876,-1626,851,-2152,350,-1652,851,-1651,851,-4153,851,-601,850,-576,876,-575,851,-2052,825,-576,876,-575,851,-576,875,-6000},
{-5430,875,-1627,826,-2051,851,-601,850,-576,851,-575,851,-600,351,-2552,826,-1651,876,-1626,826,-1702,825,-1652,851,-1651,851,-4153,851,-1627,875,-1652,225,-2252,876,-1626,851,-1651,726,-2177,425,-1677,850,-1627,876,-600,451,-1551,250,-601,850,-576,876,-575,851,-575,851,-2653,200,-6000},
{850,-2202,276,-600,876,-550,876,-576,875,-551,876,-2302,575,-601,851,-575,876,-1601,876,-4129,875,-1627,876,-4128,876,-1626,876,-1627,850,-1652,850,-1627,876,-1651,826,-4153,876,-1627,850,-1677,375,-1126,776,-575,876,-551,875,-576,851,-600,826,-2077,800,-601,851,-6000},
{3503,-1976,3478,-5355,876,-1626,876,-576,850,-601,375,-2502,826,-601,850,-576,851,-600,851,-600,451,-2027,850,-1652,851,-1651,500,-2553,250,-1701,851,-1652,825,-4179,851,-1626,851,-4279,725,-1652,850,-1652,600,-4404,851,-601,800,-651,400,-5355,801,-625,826,-625,676,-6000},
};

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

  // ---- tree: weak frames with pulses cut short or missing ----
  int read = 0;
  for (const V &r : LOGGED) {
    c = 0;
    if (tree_decode(r, c) && c == TREE_POWER) read++;
  }
  chk("all 7 weak frames from the live log decode as power", read == 7);

  // Damage clean frames of every command the way the log shows: a pulse
  // vanishes, or loses its start or its end. A damaged frame may fail to
  // decode, but must never decode as a different command.
  srand(11);
  int wrong = 0, got = 0, total = 0;
  for (int cmd = 0x11; cmd <= 0xFF; cmd += 0x11) {
    for (int it = 0; it < 2000; it++) {
      V clean = rx_tree((uint8_t) cmd), r{clean[0]};
      for (size_t i = 1; i + 1 < clean.size(); i += 2) {
        int32_t mark = clean[i], gap = clean[i + 1];
        const int roll = rand() % 100;
        int32_t lost_front = 0, lost_back = 0;
        if (roll < 8) lost_front = mark;                      // vanished
        else if (roll < 16) lost_front = 250 + rand() % 400;  // start cut off
        else if (roll < 24) lost_back = 250 + rand() % 400;   // end cut off
        mark -= lost_front + lost_back;
        if (mark < 200) {  // the receiver filters these out
          lost_back += mark;
          mark = 0;
        }
        r.back() -= lost_front;
        if (mark > 0) {
          r.push_back(mark);
          r.push_back(gap - lost_back);
        } else {
          r.back() += gap - lost_back;
        }
      }
      total++;
      c = 0;
      if (tree_decode(r, c)) {
        if (c == cmd) got++;
        else wrong++;
      }
    }
  }
  printf("  (damaged frames read: %d of %d)\n", got, total);
  chk("damaged frames never decode as another command", wrong == 0);
  chk("most damaged frames still decode", got * 10 >= total * 7);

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
