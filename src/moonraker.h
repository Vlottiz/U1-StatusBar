#pragma once
#include <ArduinoJson.h>
#include <HTTPClient.h>

// Moonraker listens on 7125. The printer's web page on port 80 (Fluidd, Mainsail) normally passes the same calls on.
static char mkDate[32] = "";      // when the last answer was sent, by the printer's clock
static const uint16_t MK_PORTS[] = {7125, 80};

// One call. Returns the HTTP code (200 only when the answer really is Moonraker's), or below 0 when nothing answered.
static int mkGet(const String &host, uint16_t port, const char *path, JsonDocument &d, int connectMs, int readMs) {
  HTTPClient http;
  http.setConnectTimeout(connectMs); http.setTimeout(readMs);
  if (!http.begin("http://" + host + ":" + String(port) + path)) return -1;
  static const char *want[] = {"Date"}; http.collectHeaders(want, 1);
  int code = http.GET();
  if (code > 0 && http.header("Date").length()) strncpy(mkDate, http.header("Date").c_str(), sizeof mkDate - 1);
  if (code == 200 && (deserializeJson(d, http.getString()) || !d["result"].is<JsonObject>())) code = -100;   // some other web page
  http.end();
  return code;
}

// Is this Moonraker? /server/info answers even while Klipper itself is still starting.
static bool mkIs(const String &host, uint16_t port, int connectMs) {
  JsonDocument d;
  return mkGet(host, port, "/server/info", d, connectMs, 2000) == 200 && !d["result"]["klippy_state"].isNull();
}

// The port that works on this address: the wanted one first, then the usual ones. 0 = none.
static uint16_t mkFindPort(const String &host, uint16_t wanted, int connectMs) {
  if (wanted && mkIs(host, wanted, connectMs)) return wanted;
  for (uint16_t p : MK_PORTS) if (p != wanted && mkIs(host, p, connectMs)) return p;
  return 0;
}

// What the printer calls itself, "" when it does not say (Klipper still starting).
static String mkName(const String &host, uint16_t port) {
  JsonDocument d;
  if (mkGet(host, port, "/printer/info", d, 1000, 2000) != 200) return String();
  return String(d["result"]["hostname"] | "");
}
