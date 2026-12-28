#ifndef GARY_PINEAPPLE_H
#define GARY_PINEAPPLE_H

// GaryPineapple: who lives in a pineapple under the sea? Your settings do.
// A typed wrapper around ESP32 Preferences (NVS) that only writes when a value changes,
// so a slider that sends 255 updates per second does not wear out the flash.
//
//   GaryPineapple home("on-air-sign");
//   home.begin();
//   GaryValue<uint8_t> brightness(home, "brightness", 153);   // default 153
//   uint8_t b = brightness;                                   // read (cached after the first read)
//   brightness = 200;                                         // writes only if it changed
//
// Call home.get()/put() with exact types (uint8_t, not a bare int literal); on the ESP32
// int32_t is `long`, so a plain `5` is ambiguous. GaryValue<T> avoids the problem.
//
// Supported types: bool, uint8_t, int16_t, uint16_t, int32_t, uint32_t, float, String.
// For structs use home.putBlob() / home.getBlob().
//
// NVS limits: namespace and key names are at most 15 characters.

#include <Arduino.h>
#include <Preferences.h>

class GaryPineapple {
 public:
  explicit GaryPineapple(const char* ns) : _ns(ns), _open(false) {}
  ~GaryPineapple() { if (_open) _prefs.end(); }

  bool begin(bool readOnly = false) {
    _open = _prefs.begin(_ns, readOnly);
    return _open;
  }

  bool has(const char* key) { return _prefs.isKey(key); }
  void remove(const char* key) { _prefs.remove(key); }
  void clear() { _prefs.clear(); }

  // Typed access. The put* calls skip the flash write if the stored value already matches.
  bool get(const char* k, bool d) { return _prefs.getBool(k, d); }
  uint8_t get(const char* k, uint8_t d) { return _prefs.getUChar(k, d); }
  int16_t get(const char* k, int16_t d) { return _prefs.getShort(k, d); }
  uint16_t get(const char* k, uint16_t d) { return _prefs.getUShort(k, d); }
  int32_t get(const char* k, int32_t d) { return _prefs.getInt(k, d); }
  uint32_t get(const char* k, uint32_t d) { return _prefs.getUInt(k, d); }
  float get(const char* k, float d) { return _prefs.getFloat(k, d); }
  String get(const char* k, const String& d) { return _prefs.getString(k, d); }

  bool put(const char* k, bool v) { return same(k, v) || write(_prefs.putBool(k, v)); }
  bool put(const char* k, uint8_t v) { return same(k, v) || write(_prefs.putUChar(k, v)); }
  bool put(const char* k, int16_t v) { return same(k, v) || write(_prefs.putShort(k, v)); }
  bool put(const char* k, uint16_t v) { return same(k, v) || write(_prefs.putUShort(k, v)); }
  bool put(const char* k, int32_t v) { return same(k, v) || write(_prefs.putInt(k, v)); }
  bool put(const char* k, uint32_t v) { return same(k, v) || write(_prefs.putUInt(k, v)); }
  bool put(const char* k, float v) { return same(k, v) || write(_prefs.putFloat(k, v)); }
  bool put(const char* k, const String& v) { return (has(k) && _prefs.getString(k, "") == v) || write(_prefs.putString(k, v)); }

  template <typename T>
  bool putBlob(const char* key, const T& value) {
    return _prefs.putBytes(key, &value, sizeof(T)) == sizeof(T);
  }
  template <typename T>
  bool getBlob(const char* key, T& value) {
    return _prefs.getBytes(key, &value, sizeof(T)) == sizeof(T);
  }

 private:
  template <typename T>
  bool same(const char* k, T v) {
    return has(k) && get(k, v) == v;
  }
  static bool write(size_t bytesWritten) { return bytesWritten > 0; }

  const char* _ns;
  Preferences _prefs;
  bool _open;
};

// A single persisted value with a RAM cache. Create it any time; it reads from flash on first
// use, so make sure home.begin() has run before the first read.
template <typename T>
class GaryValue {
 public:
  GaryValue(GaryPineapple& home, const char* key, T defaultValue)
      : _home(home), _key(key), _default(defaultValue), _value(defaultValue), _loaded(false) {}

  operator T() { return get(); }

  T get() {
    load();
    return _value;
  }

  GaryValue& operator=(T v) {
    set(v);
    return *this;
  }

  // Returns true if the value changed (and was written to flash).
  bool set(T v) {
    load();
    if (v == _value) return false;
    _value = v;
    _home.put(_key, v);
    return true;
  }

  // Re-read from flash (e.g. after another writer changed it).
  void load() {
    if (_loaded) return;
    _value = _home.get(_key, _default);
    _loaded = true;
  }
  void reload() {
    _loaded = false;
    load();
  }

 private:
  GaryPineapple& _home;
  const char* _key;
  T _default;
  T _value;
  bool _loaded;
};

#endif  // GARY_PINEAPPLE_H
