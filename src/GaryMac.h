#ifndef GARY_MAC_H
#define GARY_MAC_H

// GaryMac: a 6-byte MAC address you can parse from "aa:bb:cc:dd:ee:ff" and print back.
// Pure C++, no hardware needed.

#include <stdint.h>
#include <string.h>
#include <string>

struct GaryMac {
  uint8_t b[6];

  GaryMac() { memset(b, 0, 6); }
  explicit GaryMac(const uint8_t* bytes) { memcpy(b, bytes, 6); }

  static GaryMac broadcast() {
    GaryMac m;
    memset(m.b, 0xFF, 6);
    return m;
  }

  // Accepts ':' or '-' separators, upper or lower case. Returns false on any malformed input.
  static bool parse(const char* text, GaryMac& out) {
    if (!text) return false;
    uint8_t tmp[6];
    const char* p = text;
    for (int i = 0; i < 6; i++) {
      int hi = hexValue(*p++);
      int lo = hexValue(*p++);
      if (hi < 0 || lo < 0) return false;
      tmp[i] = (uint8_t)((hi << 4) | lo);
      if (i < 5) {
        if (*p != ':' && *p != '-') return false;
        p++;
      }
    }
    if (*p != '\0') return false;
    memcpy(out.b, tmp, 6);
    return true;
  }

  std::string str(bool upper = true) const {
    static const char* UP = "0123456789ABCDEF";
    static const char* LO = "0123456789abcdef";
    const char* digits = upper ? UP : LO;
    std::string s;
    s.reserve(17);
    for (int i = 0; i < 6; i++) {
      if (i) s += ':';
      s += digits[b[i] >> 4];
      s += digits[b[i] & 0x0F];
    }
    return s;
  }

  std::string toString(bool upper = true) const { return str(upper); }

  bool isBroadcast() const {
    for (int i = 0; i < 6; i++)
      if (b[i] != 0xFF) return false;
    return true;
  }
  bool isZero() const {
    for (int i = 0; i < 6; i++)
      if (b[i] != 0) return false;
    return true;
  }

  bool operator==(const GaryMac& o) const { return memcmp(b, o.b, 6) == 0; }
  bool operator!=(const GaryMac& o) const { return !(*this == o); }

 private:
  static int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  }
};

#endif  // GARY_MAC_H
