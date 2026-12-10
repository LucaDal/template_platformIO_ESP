#pragma once
#include "stubs.h"
#include "MyFirmware.h"
struct Network {
  void setPortalUrl(const String &) {}
  Network(const char *, bool) {}
  void WiFiBegin() {}
  bool isConnected() { return mock::wifiConnected; }
  Firmware checkVersion(const String &, const String &) {
    ++mock::otaCalls;
    return {"1.0.0", "checksum"};
  }
  bool fileDownload(const String &, const String &, const String &, const String &, const String &) {
    assert(false);
    return false;
  }
};
struct FakeESP { void restart() { assert(false); } };
inline FakeESP ESP;
