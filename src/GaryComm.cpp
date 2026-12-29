#include "GaryComm.h"
#include "GaryLog.h"

#include <esp_idf_version.h>
#include <esp_wifi.h>
#if defined(__has_include)
#if __has_include(<esp_mac.h>)
#include <esp_mac.h>  // esp_read_mac moved here in newer ESP-IDF (Arduino-ESP32 3.x and later)
#endif
#endif
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

static const char* TAG = "GaryComm";
static const int kQueueDepth = 16;

GaryComm* GaryComm::s_instance = nullptr;

// ---- ESP-NOW callback shims ------------------------------------------------------------
// The callback signatures changed between Arduino-ESP32 2.x and 3.x, and again in IDF 5.5.

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
static void onRecvShim(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  GaryComm::enqueueReceive(info->src_addr, data, len);
}
#else
static void onRecvShim(const uint8_t* mac, const uint8_t* data, int len) {
  GaryComm::enqueueReceive(mac, data, len);
}
#endif

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)
// Newer IDF passes a tx-info struct instead of the MAC. We only need the status.
static void onSentShim(const void* /*txInfo*/, esp_now_send_status_t status) {
  GaryComm::recordSent(nullptr, status == ESP_NOW_SEND_SUCCESS);
}
#else
static void onSentShim(const uint8_t* mac, esp_now_send_status_t status) {
  GaryComm::recordSent(mac, status == ESP_NOW_SEND_SUCCESS);
}
#endif

// ---- Lifecycle -------------------------------------------------------------------------

GaryComm::GaryComm()
    : _channel(1), _maxRetries(3), _retryDelay(50), _lastMaintenance(0),
      _dispatch(Dispatch::Loop), _queue(nullptr), _sent(0), _sendErrors(0),
      _deliveryFailures(0), _received(0), _dropped(0), _consecutiveFailures(0) {}

GaryComm::~GaryComm() {
  if (s_instance == this) {
    esp_now_deinit();
    s_instance = nullptr;
  }
  if (_queue) vQueueDelete((QueueHandle_t)_queue);
}

bool GaryComm::begin(const char* deviceName, const char* role, uint8_t channel) {
  if (s_instance && s_instance != this) {
    GARY_LOGE(TAG, "only one GaryComm per device");
    return false;
  }
  s_instance = this;
  _deviceName = deviceName;
  _role = role;
  _channel = channel;

  if (!_queue) _queue = xQueueCreate(kQueueDepth, sizeof(Packet));
  if (!_queue) {
    GARY_LOGE(TAG, "could not allocate receive queue");
    return false;
  }

  // Station mode with no connection: the radio is up and has a MAC, no router needed.
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_ps(WIFI_PS_NONE);  // power save adds latency to ESP-NOW
  setChannel(channel);
  delay(100);  // let the radio settle

  if (esp_now_init() != ESP_OK) {
    GARY_LOGE(TAG, "esp_now_init failed");
    return false;
  }
  esp_now_register_recv_cb(onRecvShim);
  esp_now_register_send_cb(reinterpret_cast<esp_now_send_cb_t>(onSentShim));

  GARY_LOGI(TAG, "meow. %s (%s) mac=%s channel=%d", deviceName, role,
            getMyMacAddress().c_str(), (int)getChannel());
  return true;
}

void GaryComm::setChannel(uint8_t channel) {
  _channel = channel;
  esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
  GARY_LOGD(TAG, "channel set to %d", channel);
}

void GaryComm::setVerboseLogging(bool verbose) {
  GaryLog::setLevel(verbose ? GaryLevel::Debug : GaryLevel::Info);
}

bool GaryComm::addPeer(const char* name, const char* macText, const char* role) {
  GaryPeer* p = _town.add(name, macText, role);
  if (!p) {
    GARY_LOGE(TAG, "addPeer(%s, %s) failed: bad MAC or town full", name, macText);
    return false;
  }
  return registerPeer(p->mac.b);
}

// ---- Receive ---------------------------------------------------------------------------

void GaryComm::enqueueReceive(const uint8_t* mac, const uint8_t* data, int len) {
  GaryComm* self = s_instance;
  if (!self || !self->_queue || len <= 0) return;
  Packet p;
  memcpy(p.mac, mac, 6);
  p.len = (uint8_t)(len > (int)sizeof(p.data) ? sizeof(p.data) : len);
  memcpy(p.data, data, p.len);
  self->_received++;

  if (self->_dispatch == Dispatch::Immediate) {
    self->handlePacket(p);
    return;
  }
  if (xQueueSend((QueueHandle_t)self->_queue, &p, 0) != pdTRUE) self->_dropped++;
}

void GaryComm::loop() {
  if (_queue) {
    Packet p;
    // Bounded per call so a flood cannot starve the rest of loop().
    for (int i = 0; i < kQueueDepth && xQueueReceive((QueueHandle_t)_queue, &p, 0) == pdTRUE; i++) {
      handlePacket(p);
    }
  }
  unsigned long now = millis();
  if (now - _lastMaintenance > 5000) {
    _lastMaintenance = now;
    maintainChannel();
  }
}

void GaryComm::handlePacket(const Packet& p) {
  GaryMac from(p.mac);
  _town.touch(from);
  GaryMessage msg = GaryMessage::parse(p.data, p.len);
  GARY_LOGD(TAG, "from %s: %s", from.str().c_str(), msg.toString().c_str());

  if (_onEvent) _onEvent(msg.type.c_str(), p.mac, p.data, p.len);
  if (_onLegacyMessage) {
    // Legacy behavior: with no delimiter, "command" repeats the event type.
    bool hasDelimiter = msg.command.size() || msg.data.size() || memchr(p.data, '|', p.len);
    String command = hasDelimiter ? msg.command.c_str() : msg.type.c_str();
    _onLegacyMessage(String(msg.type.c_str()), p.mac, command, String(msg.data.c_str()));
  }
  if (_onReceive) _onReceive(msg, from);
  _router.dispatch(msg, from);
}

// ---- Send ------------------------------------------------------------------------------

bool GaryComm::tell(const char* peer, const GaryMessage& msg) {
  GaryMac mac;
  if (!_town.resolve(peer, mac)) {
    GARY_LOGE(TAG, "unknown peer '%s' (not a town name or MAC)", peer);
    return false;
  }
  return tell(mac, msg);
}

bool GaryComm::tell(const char* peer, const char* type, const char* command, const char* data) {
  return tell(peer, GaryMessage(type, command ? command : "", data ? data : ""));
}

bool GaryComm::tell(const GaryMac& mac, const GaryMessage& msg) {
  std::string wire = msg.toString();
  if (wire.size() > GaryMessage::kMaxPayload) {
    GARY_LOGE(TAG, "message is %u bytes, ESP-NOW limit is %u", (unsigned)wire.size(),
              (unsigned)GaryMessage::kMaxPayload);
    return false;
  }
  return sendRaw(mac.b, reinterpret_cast<const uint8_t*>(wire.data()), wire.size());
}

bool GaryComm::tellRaw(const char* peer, const char* text) {
  GaryMac mac;
  if (!_town.resolve(peer, mac)) {
    GARY_LOGE(TAG, "unknown peer '%s' (not a town name or MAC)", peer);
    return false;
  }
  size_t len = strlen(text);
  if (len > GaryMessage::kMaxPayload) {
    GARY_LOGE(TAG, "text is %u bytes, ESP-NOW limit is %u", (unsigned)len, (unsigned)GaryMessage::kMaxPayload);
    return false;
  }
  return sendRaw(mac.b, reinterpret_cast<const uint8_t*>(text), len);
}

bool GaryComm::sendMessage(const char* peerOrMac, const String& message) {
  GaryMac mac;
  if (!_town.resolve(peerOrMac, mac)) {
    GARY_LOGE(TAG, "cannot resolve '%s'", peerOrMac);
    return false;
  }
  return sendRaw(mac.b, (const uint8_t*)message.c_str(), message.length());
}

bool GaryComm::sendMessage(const uint8_t* mac, const String& message) {
  return sendRaw(mac, (const uint8_t*)message.c_str(), message.length());
}

bool GaryComm::send(const uint8_t* mac, const uint8_t* data, size_t len) {
  return sendRaw(mac, data, len);
}

bool GaryComm::sendRaw(const uint8_t* mac, const uint8_t* data, size_t len) {
  if (len == 0 || len > GaryMessage::kMaxPayload) return false;
  if (!registerPeer(mac)) return false;
  maintainChannel();

  esp_err_t result = ESP_FAIL;
  for (int attempt = 1; attempt <= _maxRetries; attempt++) {
    result = esp_now_send(mac, data, len);
    if (result == ESP_OK) {
      _sent++;
      _consecutiveFailures = 0;
      return true;
    }
    GARY_LOGD(TAG, "send attempt %d failed (esp_err %d)", attempt, (int)result);
    if (attempt < _maxRetries) {
      esp_now_del_peer(mac);  // a stale peer entry is the usual cause
      registerPeer(mac);
      delay(_retryDelay);
    }
  }
  _sendErrors++;
  _consecutiveFailures++;
  GARY_LOGW(TAG, "send failed after %d attempts", _maxRetries);
  return false;
}

void GaryComm::recordSent(const uint8_t* mac, bool ok) {
  GaryComm* self = s_instance;
  if (!self) return;
  if (!ok) self->_deliveryFailures++;
  if (self->_onSendResult) {
    uint8_t zero[6] = {0};
    self->_onSendResult(mac ? mac : zero, ok ? ESP_NOW_SEND_SUCCESS : ESP_NOW_SEND_FAIL);
  }
}

// ---- Peers and utilities ---------------------------------------------------------------

bool GaryComm::isPeerRegistered(const uint8_t* mac) { return esp_now_is_peer_exist(mac); }

bool GaryComm::registerPeer(const uint8_t* mac, uint8_t channel, bool encrypt) {
  if (isPeerRegistered(mac)) return true;
  esp_now_peer_info_t info = {};
  memcpy(info.peer_addr, mac, 6);
  info.channel = (channel == 0) ? 0 : channel;  // 0 = follow the current channel
  info.encrypt = encrypt;
  esp_err_t err = esp_now_add_peer(&info);
  if (err != ESP_OK) {
    GARY_LOGE(TAG, "add peer %s failed (esp_err %d)", GaryMac(mac).str().c_str(), (int)err);
    return false;
  }
  return true;
}

void GaryComm::macStringToBytes(const char* macStr, uint8_t* macBytes) {
  GaryMac m;
  if (!GaryMac::parse(macStr, m)) {
    GARY_LOGE(TAG, "bad MAC '%s'", macStr);
    memset(macBytes, 0, 6);
    return;
  }
  memcpy(macBytes, m.b, 6);
}

void GaryComm::maintainChannel() {
  if (getChannel() != _channel) {
    GARY_LOGW(TAG, "channel drifted %d -> %d, correcting", (int)getChannel(), (int)_channel);
    setChannel(_channel);
  }
}

uint8_t GaryComm::getChannel() const { return WiFi.channel(); }
String GaryComm::getMyMacAddress() const { return WiFi.macAddress(); }

GaryMac GaryComm::myMac() const {
  uint8_t raw[6] = {0};
  esp_read_mac(raw, ESP_MAC_WIFI_STA);
  return GaryMac(raw);
}

void GaryComm::printDiagnostics() const {
  GARY_LOGI(TAG, "device=%s role=%s mac=%s channel=%d", _deviceName.c_str(), _role.c_str(),
            myMac().str().c_str(), (int)getChannel());
  GARY_LOGI(TAG, "sent=%u sendErrors=%u noAck=%u received=%u dropped=%u", (unsigned)_sent,
            (unsigned)_sendErrors, (unsigned)_deliveryFailures, (unsigned)_received,
            (unsigned)_dropped);
  GaryTown& town = const_cast<GaryTown&>(_town);
  for (size_t i = 0; i < town.size(); i++) {
    GaryPeer& p = town.at(i);
    if (p.everSeen) {
      GARY_LOGI(TAG, "  %s %s last seen %lus ago", p.name.c_str(), p.mac.str().c_str(),
                (millis() - p.lastSeen) / 1000);
    } else {
      GARY_LOGI(TAG, "  %s %s never seen", p.name.c_str(), p.mac.str().c_str());
    }
  }
}
