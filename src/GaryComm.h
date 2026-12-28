#ifndef GARY_COMM_H
#define GARY_COMM_H

// GaryComm: ESP-NOW transport. Gary only speaks "meow", so every message is a meow.
//
//   GaryComm comm;
//   comm.begin("OnAirSign", "On Air Sign");            // Wi-Fi STA, ESP-NOW, channel 1
//   comm.addPeer("hub", "3c:8a:1f:9d:58:48");
//   comm.router().on("ON_AIR_SIGN", "ON", [](const GaryMessage& m, const GaryMac& from) { ... });
//   comm.meow("hub", "HEARTBEAT", "on-air", "IDLE");   // same as comm.tell(...)
//   void loop() { comm.loop(); }                       // handlers run here
//
// Receive handling: ESP-NOW calls back on the Wi-Fi task, where Serial, FastLED.show() and
// delay() are unsafe. GaryComm queues packets and runs your handlers from loop().
// If a sketch never calls loop(), use comm.setDispatch(GaryComm::Dispatch::Immediate).
//
// Only one GaryComm may exist per device (ESP-NOW has a single receive callback).
//
// The legacy GaryComm API (sendMessage, onEvent, onMessage, registerPeer, macStringToBytes)
// still works so existing projects can migrate one call at a time.

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <functional>
#include "GaryMac.h"
#include "GaryMessage.h"
#include "GaryRouter.h"
#include "GaryTown.h"
#include "GaryVersion.h"


// Legacy callback shapes (GaryComm 0.5).
typedef std::function<void(const char* eventType, const uint8_t* mac, const uint8_t* data, int len)> GaryEventCallback;
typedef std::function<void(const uint8_t* mac, esp_now_send_status_t status)> GarySendCallback;
typedef std::function<void(const String& eventType, const uint8_t* mac, const String& command, const String& data)> GaryMessageCallback;

class GaryComm {
 public:
  enum class Dispatch { Loop, Immediate };
  typedef std::function<void(const GaryMessage&, const GaryMac& from)> ReceiveCallback;

  GaryComm();
  ~GaryComm();

  // Wi-Fi station mode (no router needed), power save off, ESP-NOW up. Returns false on failure.
  bool begin(const char* deviceName, const char* role = "", uint8_t channel = 1);
  void loop();

  // --- Who is in town -------------------------------------------------------------------
  GaryTown& town() { return _town; }
  GaryRouter& router() { return _router; }
  bool addPeer(const char* name, const char* macText, const char* role = "");

  // --- Sending --------------------------------------------------------------------------
  // `peer` is a name from the town or a MAC string.
  bool tell(const char* peer, const GaryMessage& msg);
  bool tell(const char* peer, const char* type, const char* command = "", const char* data = "");
  bool tell(const GaryMac& mac, const GaryMessage& msg);
  bool meow(const char* peer, const char* type, const char* command = "", const char* data = "") {
    return tell(peer, type, command, data);
  }
  bool broadcast(const GaryMessage& msg) { return tell(GaryMac::broadcast(), msg); }

  // Send text as is, with no TYPE|COMMAND|DATA structure (for free-form lines such as logs).
  bool tellRaw(const char* peer, const char* text);

  // --- Receiving ------------------------------------------------------------------------
  // Called for every message, before the router. Use the router for per-type handlers.
  void onReceive(const ReceiveCallback& cb) { _onReceive = cb; }
  void onSendResult(const GarySendCallback& cb) { _onSendResult = cb; }
  void setDispatch(Dispatch mode) { _dispatch = mode; }

  // --- Legacy API -----------------------------------------------------------------------
  bool sendMessage(const char* peerOrMac, const String& message);
  bool sendMessage(const uint8_t* mac, const String& message);
  bool send(const uint8_t* mac, const uint8_t* data, size_t len);
  void onEvent(const GaryEventCallback& cb) { _onEvent = cb; }
  void onMessage(const GaryMessageCallback& cb) { _onLegacyMessage = cb; }
  void macStringToBytes(const char* macStr, uint8_t* macBytes);
  bool isPeerRegistered(const uint8_t* mac);
  bool registerPeer(const uint8_t* mac, uint8_t channel = 0, bool encrypt = false);

  // --- Configuration and status ---------------------------------------------------------
  void setVerboseLogging(bool verbose);
  void setChannel(uint8_t channel);
  void setRetryCount(int retries) { _maxRetries = retries < 1 ? 1 : retries; }
  void setRetryDelay(unsigned long ms) { _retryDelay = ms; }

  uint8_t getChannel() const;
  String getMyMacAddress() const;
  GaryMac myMac() const;
  void printDiagnostics() const;

  uint32_t sentCount() const { return _sent; }
  uint32_t sendErrors() const { return _sendErrors; }       // esp_now_send() refused the packet
  uint32_t deliveryFailures() const { return _deliveryFailures; }  // no ACK from the peer
  uint32_t receivedCount() const { return _received; }
  uint32_t droppedCount() const { return _dropped; }        // receive queue was full

  // Internal: called by the ESP-NOW callback shims. Not for application code.
  static void enqueueReceive(const uint8_t* mac, const uint8_t* data, int len);
  static void recordSent(const uint8_t* mac, bool ok);

 private:
  struct Packet {
    uint8_t mac[6];
    uint8_t len;
    uint8_t data[GaryMessage::kMaxPayload];
  };

  void handlePacket(const Packet& p);
  void maintainChannel();
  bool sendRaw(const uint8_t* mac, const uint8_t* data, size_t len);
  static GaryComm* s_instance;

  GaryTown _town;
  GaryRouter _router;
  String _deviceName;
  String _role;
  uint8_t _channel;
  int _maxRetries;
  unsigned long _retryDelay;
  unsigned long _lastMaintenance;
  Dispatch _dispatch;
  void* _queue;  // QueueHandle_t, kept opaque so this header stays light

  ReceiveCallback _onReceive;
  GarySendCallback _onSendResult;
  GaryEventCallback _onEvent;
  GaryMessageCallback _onLegacyMessage;

  volatile uint32_t _sent;
  volatile uint32_t _sendErrors;
  volatile uint32_t _deliveryFailures;
  volatile uint32_t _received;
  volatile uint32_t _dropped;
  uint32_t _consecutiveFailures;
};

#endif  // GARY_COMM_H
