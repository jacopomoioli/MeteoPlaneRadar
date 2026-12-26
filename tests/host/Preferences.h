#pragma once
#include "Arduino.h"
#include <cassert>
#include <map>
#include <variant>

// Keep NVS value types distinct: a uint32_t cannot be read from an old byte key.
class Preferences {
  using Value = std::variant<uint8_t, int8_t, uint16_t, uint32_t, double, bool, String>;
  inline static std::map<String, Value> data;
  bool active = false;
  bool locked = false;
  template<class T> T get(const char* key, T fallback) const {
    assert(active);
    auto it = data.find(key);
    if (it == data.end()) return fallback;
    const T* value = std::get_if<T>(&it->second);
    return value ? *value : fallback;
  }
  template<class T> size_t put(const char* key, T value) {
    assert(active && !locked && strlen(key) <= 15);
    data[key] = value;
    return sizeof(T);
  }
public:
  bool begin(const char*, bool readOnly = false) {
    assert(!active);
    active = true;
    locked = readOnly;
    return true;
  }
  void end() { active = false; }
  bool isKey(const char* key) { return data.count(key); }
  bool remove(const char* key) { assert(active && !locked); return data.erase(key); }
  bool clear() { assert(active && !locked); data.clear(); return true; }
  size_t getBytes(const char* key, void* dst, size_t capacity) {
    auto value = get(key, String{});
    if (value.size() > capacity) return 0;
    memcpy(dst, value.data(), value.size());
    return value.size();
  }
  size_t putBytes(const char* key, const void* src, size_t size) {
    put(key, String(static_cast<const char*>(src), size));
    return size;
  }
  #define ACCESSORS(Name, T) \
    T get##Name(const char* key, T fallback = {}) { return get(key, fallback); } \
    size_t put##Name(const char* key, T value) { return put(key, value); }
  ACCESSORS(UChar, uint8_t)
  ACCESSORS(Char, int8_t)
  ACCESSORS(UShort, uint16_t)
  ACCESSORS(UInt, uint32_t)
  ACCESSORS(Double, double)
  ACCESSORS(Bool, bool)
  #undef ACCESSORS
  size_t getString(const char* key, char* dst, size_t capacity) {
    const auto value = get(key, String{});
    if (value.size() >= capacity) return 0;
    memcpy(dst, value.c_str(), value.size() + 1);
    return value.size();
  }
  size_t putString(const char* key, const char* value) {
    put(key, String(value));
    return strlen(value);
  }
};
