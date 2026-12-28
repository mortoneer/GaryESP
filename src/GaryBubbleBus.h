#ifndef GARY_BUBBLEBUS_H
#define GARY_BUBBLEBUS_H

// GaryBubbleBus: the Bubble Bus carries messages from the surface to Bikini Bottom.
// An ESP32 that hosts its own Wi-Fi access point and turns HTTP requests into ESP-NOW messages,
// so a web page or phone can drive the rest of your devices. Generalized from karen-webserver.
//
// OPTIONAL: include this header explicitly and add to lib_deps:
//     https://github.com/ESP32Async/ESPAsyncWebServer.git
//     https://github.com/ESP32Async/AsyncTCP.git
//
//   GaryComm comm;
//   GaryBubbleBus bus(comm);
//   setup(): comm.begin("bridge", "HTTP bridge");
//            comm.addPeer("karen", "8c:4f:00:30:60:9c");
//            bus.setToken("choose-a-secret");            // strongly recommended
//            bus.begin("karencomputer", "a-real-password");
//   loop():  comm.loop(); bus.loop();
//
// Endpoints
//   GET  /status          {"status":"online","mode":"bridge","mac":"...","sent":N}
//   POST /relay           body:  <peer name or MAC>|<TYPE>|<COMMAND>|<DATA>
//                         e.g.   karen|KAREN|rainbow        header: X-Gary-Token: <token>
//   OPTIONS /relay        CORS preflight
//
// Requests are queued and sent from loop(), never from the HTTP task. setRepeat(1, 250) sends
// each relayed message twice, 250 ms apart (the old webserver did this by hand because
// ESP-NOW has no retry on a missed ACK).
//
// Security: with no token, anyone who joins the access point can send commands. The Wi-Fi
// password protects the AP; the token protects against other pages/devices on it. Neither
// is a substitute for keeping the bridge off networks you do not control.

#include <Arduino.h>
#include <functional>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <WiFi.h>
#include "GaryComm.h"
#include "GaryLog.h"

class GaryBubbleBus {
 public:
  explicit GaryBubbleBus(GaryComm& comm, uint16_t port = 80)
      : _comm(comm), _server(port), _repeats(0), _gapMs(250), _mux(portMUX_INITIALIZER_UNLOCKED) {
    memset(_slots, 0, sizeof(_slots));
  }

  void setToken(const char* token) { _token = token; }
  void setRepeat(uint8_t extraSends, unsigned long gapMs = 250) {
    _repeats = extraSends;
    _gapMs = gapMs;
  }
  void setAllowOrigin(const char* origin) { _origin = origin; }

  // Hide the access point's SSID (clients must type the network name). Call before begin().
  void setHiddenSsid(bool hidden) { _hidden = hidden; }

  // Called from loop() each time a queued message is sent, e.g. to blink an LED.
  void onRelay(const std::function<void(const char* target, const char* payload)>& cb) { _onRelay = cb; }

  // Starts the access point (password must be 8+ characters) and the HTTP server.
  bool begin(const char* ssid, const char* password, uint8_t channel = 1) {
    if (!password || strlen(password) < 8) {
      GARY_LOGE("BubbleBus", "AP password must be at least 8 characters");
      return false;
    }
    // Keep the AP on the ESP-NOW channel or the radio will hop between them.
    if (!WiFi.softAP(ssid, password, channel, _hidden)) {
      GARY_LOGE("BubbleBus", "softAP failed");
      return false;
    }
    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", _origin.c_str());
    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Private-Network", "true");
    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Headers", "Content-Type, X-Gary-Token");

    _server.on("/status", HTTP_GET, [this](AsyncWebServerRequest* req) {
      char json[160];
      snprintf(json, sizeof(json), "{\"status\":\"online\",\"mode\":\"bridge\",\"mac\":\"%s\",\"sent\":%u}",
               _comm.myMac().str().c_str(), (unsigned)_comm.sentCount());
      req->send(200, "application/json", json);
    });

    _server.on("/relay", HTTP_OPTIONS, [](AsyncWebServerRequest* req) { req->send(204); });

    _server.on("/relay", HTTP_POST, [](AsyncWebServerRequest*) {}, nullptr,
               [this](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
                 if (_token.length()) {
                   const AsyncWebHeader* h = req->getHeader("X-Gary-Token");
                   if (!h || h->value() != _token) {
                     req->send(401);
                     return;
                   }
                 }
                 // Bodies are tiny. Reject anything that arrives in pieces or is too large.
                 if (index != 0 || len != total || total > kMaxBody) {
                   req->send(413);
                   return;
                 }
                 String body((const char*)data, len);
                 body.trim();
                 int bar = body.indexOf('|');
                 if (bar <= 0 || bar + 1 >= (int)body.length()) {
                   req->send(400);
                   return;
                 }
                 String target = body.substring(0, bar);
                 String payload = body.substring(bar + 1);
                 GaryMac probe;
                 if (!_comm.town().resolve(target.c_str(), probe)) {
                   req->send(404, "text/plain", "unknown peer");
                   return;
                 }
                 req->send(enqueue(target.c_str(), payload.c_str()) ? 202 : 429);
               });

    _server.begin();
    GARY_LOGI("BubbleBus", "AP '%s' up, http://%s/", ssid, WiFi.softAPIP().toString().c_str());
    return true;
  }

  // Sends queued relays that are due. Call every loop().
  void loop() {
    for (uint8_t i = 0; i < kSlots; i++) {
      Slot copy;
      bool due = false;
      portENTER_CRITICAL(&_mux);
      if (_slots[i].used && (long)(millis() - _slots[i].dueAt) >= 0) {
        copy = _slots[i];
        if (_slots[i].remaining > 1) {
          _slots[i].remaining--;
          _slots[i].dueAt = millis() + _gapMs;
        } else {
          _slots[i].used = false;
        }
        due = true;
      }
      portEXIT_CRITICAL(&_mux);
      if (due) {
        _comm.tell(copy.target, GaryMessage::parse(std::string(copy.payload)));
        if (_onRelay) _onRelay(copy.target, copy.payload);
      }
    }
  }

 private:
  static const size_t kMaxBody = 300;
  static const uint8_t kSlots = 8;

  struct Slot {
    bool used;
    uint8_t remaining;
    unsigned long dueAt;
    char target[40];
    char payload[GaryMessage::kMaxPayload + 1];
  };

  bool enqueue(const char* target, const char* payload) {
    if (strlen(target) >= sizeof(Slot::target) || strlen(payload) > GaryMessage::kMaxPayload) return false;
    bool ok = false;
    portENTER_CRITICAL(&_mux);
    for (uint8_t i = 0; i < kSlots; i++) {
      if (!_slots[i].used) {
        _slots[i].used = true;
        _slots[i].remaining = 1 + _repeats;
        _slots[i].dueAt = millis();
        strcpy(_slots[i].target, target);
        strcpy(_slots[i].payload, payload);
        ok = true;
        break;
      }
    }
    portEXIT_CRITICAL(&_mux);
    return ok;
  }

  GaryComm& _comm;
  AsyncWebServer _server;
  String _token;
  String _origin = "*";
  bool _hidden = false;
  std::function<void(const char*, const char*)> _onRelay;
  uint8_t _repeats;
  unsigned long _gapMs;
  Slot _slots[kSlots];
  portMUX_TYPE _mux;
};

#endif  // GARY_BUBBLEBUS_H
