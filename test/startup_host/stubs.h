#pragma once
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
using String = std::string;
#define F(value) value
#define PSTR(value) value

namespace mock {
inline unsigned long now = 0, wifiDuration = 0;
inline bool storageReady = true, provisioningReady = true, cached = true;
inline bool wifiShouldConnect = true, wifiConnected = false, fetchSuccess = true;
inline bool mqttReady = true, mqttConnected = false, otaReady = false, otaDue = false;
inline bool mqttConfigured = true, bundleChanged = true, mqttAuthenticationError = false;
inline void (*mqttMessage)(char *, uint8_t *, unsigned int) = nullptr;
inline const char *notificationStamp = "";
inline bool otaBecomesDueOnFetch = false;
inline bool scheduleReady = true;
inline int wifiCalls = 0, wifiAlive = 0, fetchCalls = 0, mqttCalls = 0, otaCalls = 0;
inline std::vector<std::string> events, messages;
}
inline unsigned long millis() { return mock::now; }
inline void delay(unsigned long value) { mock::now += value; }
struct FakeSerial {
  void begin(int baud) { assert(baud == 115200); mock::events.push_back("serial"); }
  void println(const char *message) { mock::messages.emplace_back(message); }
  template<class... Args> void printf(const char *format, Args... args) {
    char message[256];
    std::snprintf(message, sizeof(message), format, args...);
    mock::messages.emplace_back(message);
  }
};
inline FakeSerial Serial;
struct FakeWiFi { bool isConnected() { return mock::wifiConnected; } };
inline FakeWiFi WiFi;
struct ScheduleManager {
  struct Job {
    const char *expression;
    void (*action)();
    uint16_t windowMinutes;
  };
  explicit ScheduleManager(Job (&jobs)[1]) : ota(jobs[0]) {}
  bool begin() { return mock::scheduleReady; }
  bool isDue(time_t) const { return mock::scheduleReady && mock::otaDue && !taken; }
  bool take(size_t index, time_t now) {
    if (index != 0 || !isDue(now)) return false;
    taken = true;
    return true;
  }
  void run(time_t now) {
    if (take(0, now)) ota.action();
  }

  const Job &ota;
  bool taken = false;
};
struct DeviceSetupManager {
  bool begin() {
    mock::events.push_back("provisioning");
    return mock::storageReady && mock::provisioningReady;
  }
  const char *portalServerIp() { return "portal.test/api"; }
  const char *deviceCode() { return "device-code"; }
  const char *deviceTypeId() { return "sensor"; }
  const char *deviceSecret() { return "secret"; }
  const String &wifiApPassword() const {
    static const String password("test-ap-password");
    return password;
  }
  const char *wifiSsid() { return "Host Setup"; }
};
struct LiteWiFiManager {
  LiteWiFiManager() { ++mock::wifiAlive; }
  ~LiteWiFiManager() { --mock::wifiAlive; }
  bool begin(const char *ssid, const char *password) {
    assert(std::string(ssid) == "Host Setup");
    assert(std::string(password) == "test-ap-password");
    ++mock::wifiCalls;
    mock::events.push_back("wifi");
    mock::now += mock::wifiDuration;
    return mock::wifiConnected = mock::wifiShouldConnect;
  }
};
struct JsonObject {};
struct JsonDocument {
  bool null{false};
  const char *configurationTopic{nullptr};
  const char *event{nullptr};
  const char *stamp{nullptr};
  bool isNull() const { return null; }
  struct Value {
    const char *text;
    const char *operator|(const char *fallback) const { return text ? text : fallback; }
    bool operator!=(const char *expected) const { return !text || std::strcmp(text, expected) != 0; }
  };
  Value operator[](const char *key) const {
    if (std::strcmp(key, "event") == 0) return {event};
    if (std::strcmp(key, "updatedAt") == 0) return {stamp};
    return {configurationTopic};
  }
};
inline bool deserializeJson(JsonDocument &notice, uint8_t *, unsigned) {
  notice.event = "configuration.updated";
  notice.stamp = mock::notificationStamp;
  return false;
}
struct FakeDocument {
  bool available = false;
  bool isNull() const { return !available; }
  template<class T> bool is() const { return available; }
};
struct DeviceProps {
  String portal() const { return "https://portal.test/api"; }
  JsonDocument mqtt() const { return {!document.available || !mock::mqttConfigured}; }
  FakeDocument document;
  bool begin(const char *, const char *, const char *) {
    mock::events.push_back("cache");
    return document.available = mock::cached;
  }
  bool fetchAndStoreIfChanged(bool *changed = nullptr) {
    assert(mock::wifiConnected && !mock::mqttConnected);
    if (changed) *changed = mock::fetchSuccess && mock::bundleChanged;
    ++mock::fetchCalls;
    mock::events.push_back("properties.fetch");
    if (mock::otaBecomesDueOnFetch) mock::otaDue = true;
    if (mock::fetchSuccess) document.available = true;
    return mock::fetchSuccess;
  }
  const FakeDocument &json() const { return document; }
};
using MQTTMessageCallback = void (*)(char *topic, uint8_t *payload, unsigned int length);
struct MQTTManager {
  enum class Error { None, Authentication };
  JsonDocument topics(const char *) const { return {false, "device/configuration"}; }
  bool hasConfiguration = false;
  void useConfiguration(JsonDocument configuration) { hasConfiguration = !configuration.isNull(); }
  struct ErrorInfo {
    Error code = Error::None;
    const char *message = "No error";
    int mqttError = 0, connack = 0, httpStatus = 0, tlsError = 0;
  };
  bool reconnect = true;
  void (*connectedCallback)() = nullptr;
  void (*disconnectedCallback)() = nullptr;
  void onConnected(void (*callback)()) { connectedCallback = callback; }
  void onDisconnected(void (*callback)()) { disconnectedCallback = callback; }
  void resume() { reconnect = true; }
  ErrorInfo lastError() { return {mock::mqttAuthenticationError ? Error::Authentication : Error::None}; }
  bool begin(const char *, MQTTMessageCallback callback) {
    mock::events.push_back("mqtt.begin");
    mock::mqttMessage = callback;
    return mock::mqttReady;
  }
  bool connected() { return mock::mqttConnected; }
  bool connect() {
    assert(mock::wifiConnected && hasConfiguration);
    ++mock::mqttCalls;
    mock::events.push_back("mqtt.connect");
    mock::mqttConnected = true;
    if (connectedCallback) connectedCallback();
    return true;
  }
  void disconnect() {
    reconnect = false;
    mock::events.push_back("mqtt.disconnect");
    if (mock::mqttConnected && disconnectedCallback) disconnectedCallback();
    mock::mqttConnected = false;
  }
  bool loop() {
    if (!mock::wifiConnected) {
      mock::events.push_back("mqtt.disconnect");
      mock::mqttConnected = false;
      return false;
    }
    if (!mock::mqttConnected && reconnect && hasConfiguration) return connect();
    return mock::mqttConnected;
  }
};
#ifndef TEST_REAL_OTA
struct SimpleOTA {
  void setPortalUrl(const String &) {}
  void begin(const char *, const char *, const char *, const char *, bool) {
    mock::events.push_back("ota.begin");
    mock::otaReady = true;
  }
  bool isCheckDue(unsigned long) { return mock::otaReady && mock::otaDue; }
  bool checkUpdates(unsigned long seconds) {
    assert(mock::otaReady && mock::wifiConnected && !mock::mqttConnected);
    ++mock::otaCalls;
    mock::events.push_back("ota.check:" + std::to_string(seconds));
    return true;
  }
};
#endif
