#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>
namespace esphome {
extern std::map<uint32_t, std::vector<uint8_t>> fake_prefs;
class ESPPreferenceObject { public: ESPPreferenceObject() {} ESPPreferenceObject(uint32_t k) : key_(k) {}
  template<typename T> bool save(const T *src) { auto &v = fake_prefs[key_]; v.resize(sizeof(T)); memcpy(v.data(), src, sizeof(T)); return true; }
  template<typename T> bool load(T *dest) { auto it = fake_prefs.find(key_); if (it == fake_prefs.end() || it->second.size() != sizeof(T)) return false; memcpy(dest, it->second.data(), sizeof(T)); return true; }
 protected: uint32_t key_{0}; };
class ESPPreferences { public: template<typename T> ESPPreferenceObject make_preference(uint32_t type) { return ESPPreferenceObject(type); } };
extern ESPPreferences *global_preferences;
}
