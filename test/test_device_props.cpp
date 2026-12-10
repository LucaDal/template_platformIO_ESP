#include "DeviceProps.h"
#include <cassert>

int main() {
  deviceMock::connected = true;
  DeviceProps portal;
  assert(!portal.begin("old.test/api", "A", "secret"));
  portalMock::bundle = R"({"schemaVersion":1,"properties":{"offset":3},"mqtt":null,"nextPortalUrl":"https://new.test/api"})";
  portalMock::tag = "\"" + std::string(64, 'a') + "\"";
  bool changed = false;
  assert(portal.fetchAndStoreIfChanged(&changed) && changed && portal.GetInt("offset") == 3);
  assert(portal.portal() == "https://old.test/api");
  portalMock::status = 503;
  assert(!portal.fetchAndStoreIfChanged(&changed) && !changed && portalMock::url.find("https://new.test/") == 0);
  assert(portalMock::lastValidator.empty() && portal.portal() == "https://old.test/api");
  portalMock::status = 304;
  changed = true;
  assert(portal.fetchAndStoreIfChanged(&changed) && !changed && portalMock::url.find("https://old.test/") == 0);
  assert(portalMock::lastValidator == portalMock::tag);
  portalMock::status = 200;
  deviceMock::failRename = true;
  assert(!portal.fetchAndStoreIfChanged() && portal.portal() == "https://old.test/api");
  deviceMock::failRename = false;
  assert(portal.fetchAndStoreIfChanged());
  assert(portal.fetchAndStoreIfChanged() && portal.portal() == "https://new.test/api");
  DeviceProps reboot;
  assert(reboot.begin("old.test/api", "A", "secret") && reboot.portal() == portal.portal());
}
