#ifndef GARY_TOWN_H
#define GARY_TOWN_H

// GaryTown: Bikini Bottom's phone book. Named peers, their MACs, and when each was last heard.
// Replaces the per-project MAC string + byte array pairs, KarenComm's device registry, and
// GaryHub's raw-EEPROM list.
//
//   town.add("audio",  "3c:8a:1f:9d:58:48", "Audio player");
//   town.add("karen",  "8c:4f:00:30:60:9c");
//   town.macOf("audio", mac);          // lookup by name
//   town.touch(senderMac);             // call on every received message
//   town.isOnline("karen", 15000);     // heard from in the last 15 s?
//
// Persistence: town.serialize() / town.load(text) give a compact string you can keep in a
// GaryPineapple setting.

#include <stdlib.h>
#include <string>
#include <vector>
#include "GaryMac.h"
#include "GaryTimers.h"

struct GaryPeer {
  std::string name;
  std::string role;
  GaryMac mac;
  unsigned long lastSeen;
  bool everSeen;
  std::string status;  // last status text reported (see GaryTrail)
};

class GaryTown {
 public:
  explicit GaryTown(size_t maxPeers = 16) : _capacity(maxPeers), _autoAdd(true) {}

  // Unknown senders get added as "?aabbcc" so you can see them in listings. Default: true.
  void setAutoAdd(bool on) { _autoAdd = on; }

  // Add or update a peer. Returns nullptr if the MAC is malformed or the town is full.
  GaryPeer* add(const char* name, const char* macText, const char* role = "") {
    GaryMac mac;
    if (!GaryMac::parse(macText, mac)) return nullptr;
    return add(name, mac, role);
  }

  GaryPeer* add(const char* name, const GaryMac& mac, const char* role = "") {
    GaryPeer* existing = findByName(name);
    if (!existing) existing = findByMac(mac);
    if (existing) {
      existing->name = name;
      existing->mac = mac;
      existing->role = role;
      return existing;
    }
    if (_peers.size() >= _capacity) return nullptr;
    GaryPeer p;
    p.name = name;
    p.role = role;
    p.mac = mac;
    p.lastSeen = 0;
    p.everSeen = false;
    _peers.push_back(p);
    return &_peers.back();
  }

  GaryPeer* findByName(const char* name) {
    for (size_t i = 0; i < _peers.size(); i++)
      if (_peers[i].name == name) return &_peers[i];
    return nullptr;
  }

  GaryPeer* findByMac(const GaryMac& mac) {
    for (size_t i = 0; i < _peers.size(); i++)
      if (_peers[i].mac == mac) return &_peers[i];
    return nullptr;
  }

  // Resolve a name ("audio") or a MAC string ("3c:8a:...") to a MAC.
  bool resolve(const char* nameOrMac, GaryMac& out) {
    GaryPeer* p = findByName(nameOrMac);
    if (p) {
      out = p->mac;
      return true;
    }
    return GaryMac::parse(nameOrMac, out);
  }

  // Record that we heard from this MAC. Adds it as "?xxxxxx" if unknown and auto-add is on.
  GaryPeer* touch(const GaryMac& mac) {
    GaryPeer* p = findByMac(mac);
    if (!p && _autoAdd && !mac.isBroadcast()) {
      std::string tag = "?";
      std::string full = mac.str(false);
      tag += full.substr(9, 2) + full.substr(12, 2) + full.substr(15, 2);
      p = add(tag.c_str(), mac, "unknown");
    }
    if (p) {
      p->lastSeen = millis();
      p->everSeen = true;
    }
    return p;
  }

  bool isOnline(const char* name, unsigned long withinMs = 30000) {
    GaryPeer* p = findByName(name);
    return p && p->everSeen && (millis() - p->lastSeen) <= withinMs;
  }

  size_t size() const { return _peers.size(); }
  GaryPeer& at(size_t i) { return _peers[i]; }
  void clear() { _peers.clear(); }

  // "name,role,mac;name,role,mac" with ',' ';' '%' escaped as %2C %3B %25.
  std::string serialize() const {
    std::string out;
    for (size_t i = 0; i < _peers.size(); i++) {
      if (i) out += ';';
      out += escape(_peers[i].name) + "," + escape(_peers[i].role) + "," + _peers[i].mac.str();
    }
    return out;
  }

  // Replaces the current list. Malformed entries are skipped. Returns the number loaded.
  size_t load(const std::string& text) {
    _peers.clear();
    size_t start = 0;
    while (start <= text.size()) {
      size_t end = text.find(';', start);
      if (end == std::string::npos) end = text.size();
      std::string entry = text.substr(start, end - start);
      size_t c1 = entry.find(',');
      size_t c2 = (c1 == std::string::npos) ? std::string::npos : entry.find(',', c1 + 1);
      if (c2 != std::string::npos) {
        std::string name = unescape(entry.substr(0, c1));
        std::string role = unescape(entry.substr(c1 + 1, c2 - c1 - 1));
        std::string mac = entry.substr(c2 + 1);
        add(name.c_str(), mac.c_str(), role.c_str());
      }
      start = end + 1;
    }
    return _peers.size();
  }

 private:
  static std::string escape(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
      if (s[i] == ',') o += "%2C";
      else if (s[i] == ';') o += "%3B";
      else if (s[i] == '%') o += "%25";
      else o += s[i];
    }
    return o;
  }
  static std::string unescape(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
      if (s[i] == '%' && i + 2 < s.size()) {
        std::string code = s.substr(i, 3);
        if (code == "%2C") { o += ','; i += 2; continue; }
        if (code == "%3B") { o += ';'; i += 2; continue; }
        if (code == "%25") { o += '%'; i += 2; continue; }
      }
      o += s[i];
    }
    return o;
  }

  std::vector<GaryPeer> _peers;
  size_t _capacity;
  bool _autoAdd;
};

#endif  // GARY_TOWN_H
