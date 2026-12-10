#pragma once
#include "Arduino.h"
#include "CommonTLS.h"
#include <sstream>
namespace portalMock {
inline String bundle, tag, url, lastValidator;
inline int status = 200;
}
struct HTTPClient {
  std::istringstream input;
  String url, validator;
  std::string response;
  void useHTTP10(bool) {}
  void setReuse(bool) {}
  bool begin(TLSClient &, const String &next) { portalMock::url = url = next; return true; }
  void collectHeaders(const char **, size_t) {}
  String header(const char *name) { return !strcmp(name, "ETag") ? portalMock::tag : String(); }
  void addHeader(const char *key, const String &v) { if (!strcmp(key, "If-None-Match")) validator = v; }
  int GET() {
    response = portalMock::bundle;
    portalMock::lastValidator = validator;
    return portalMock::status;
  }
  int getSize() { return response.size(); }
  std::istringstream &getStream() { input.str(response); return input; }
  void end() {}
};
