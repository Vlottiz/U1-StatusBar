#include "config.h"
#include "fx_list.h"
#include <Preferences.h>
#include <memory>
#include <ArduinoJson.h>
#include <nvs.h>

Config cfg;

static_assert(sizeof FX_LIST / sizeof FX_LIST[0] == FX_COUNT, "fx_list.h and EffectId must have the same length");

static const char *STATE_NAMES[ST_COUNT] = {
  "Offline", "Idle", "Heating", "Printing", "Paused", "Complete", "Error",
  "Homing", "Bed leveling", "Nozzle cleaning", "Loading filament", "Unloading filament", "Calibrating", "Tool change",
  "First layer", "Almost done", "Out of filament", "Cancelled", "Cooling down"
};

bool isPrivateIp(const String &s) {
  IPAddress ip;
  if (!ip.fromString(s)) return false;           // names like "example.com" are not accepted
  uint8_t a = ip[0], b = ip[1];
  return a == 10 || (a == 172 && b >= 16 && b <= 31) || (a == 192 && b == 168) || (a == 169 && b == 254);
}

uint32_t effectColor(uint8_t id, int which) { return id >= FX_COUNT ? 0xFFFFFF : which ? FX_LIST[id].c2 : FX_LIST[id].c1; }
const char *effectName(uint8_t id) { return id < FX_COUNT ? FX_LIST[id].name : "?"; }
bool effectEnabled(uint8_t id) { return id < FX_COUNT && FX_LIST[id].enabled; }
const char *stateName(uint8_t id) { return id < ST_COUNT ? STATE_NAMES[id] : "?"; }

static Look L(uint8_t e, uint32_t c1, uint32_t c2, uint8_t s, uint8_t b) {
  Look l; l.effect = e; l.c1 = c1; l.c2 = c2; l.speed = s; l.bright = b; return l;
}

void configDefaults() {
  cfg = Config();
  cfg.states[ST_OFFLINE]  = L(FX_TWINKLE,  0xFFFFFF, 0x6080FF, 30, 50);
  cfg.states[ST_IDLE]     = L(FX_ORBIT,    0xFFB060, 0x5AA0FF, 30, 70);
  cfg.states[ST_HEATING]  = L(FX_HEATUP,   0x3060FF, 0xFF4010, 50, 100);
  cfg.states[ST_PRINTING] = L(FX_LAYERS,   0x40D8B0, 0xFF6020, 50, 100);
  cfg.states[ST_PAUSED]   = L(FX_BREATHE,  0xFF8000, 0x000000, 50, 100);
  cfg.states[ST_COMPLETE] = L(FX_HYPER,    0xFFFFFF, 0x2060FF, 50, 100);
  cfg.states[ST_ERROR]    = L(FX_REDALERT, 0xFF0000, 0xFFFFFF, 60, 100);
  cfg.states[ST_HOMING]   = L(FX_HOMING,   0xFFFFFF, 0x40A0FF, 50, 100);
  cfg.states[ST_LEVEL]    = L(FX_PROBE,    0x40E0C0, 0xFFFFFF, 50, 100);
  cfg.states[ST_CLEAN]    = L(FX_WIPE,     0x60D0FF, 0xFF7020, 50, 100);
  cfg.states[ST_LOAD]     = L(FX_FEED,     0x50E080, 0x002010, 50, 100);
  cfg.states[ST_UNLOAD]   = L(FX_PULL,     0xFFA030, 0x201000, 50, 100);
  cfg.states[ST_CALIB]    = L(FX_SONAR,    0xB090FF, 0x080014, 50, 100);
  cfg.states[ST_TOOL]     = L(FX_SWAP,     0x40A0FF, 0xFFA060, 50, 100);
  cfg.states[ST_FIRST]    = L(FX_LAYERS,   0x8090FF, 0xFFD060, 35, 100);
  cfg.states[ST_LAST]     = L(FX_PROGRESS, 0x60FF90, 0x004020, 70, 100);
  cfg.states[ST_RUNOUT]   = L(FX_FLASH,    0xFF6000, 0x100400, 25, 100);
  cfg.states[ST_CANCEL]   = L(FX_BREATHE,  0xFF2040, 0x000000, 40, 80);
  cfg.states[ST_COOL]     = L(FX_HEATUP,   0x2040FF, 0xFF3010, 25, 60);
  cfg.manualLook          = L(FX_ORBIT,    0xFFB060, 0x5AA0FF, 40, 100);
  cfg.tripleLooks[0]      = L(FX_AMBULANCE, 0xFF0000, 0xFFFFFF, 50, 100);
  cfg.tripleLooks[1]      = L(FX_AURORA,   0x00FF80, 0xA040FF, 50, 100);
  cfg.tripleLooks[2]      = L(FX_COMET,    0x60C0FF, 0xFF4000, 50, 100);
}

static String hex6(uint32_t c) { char b[8]; snprintf(b, sizeof b, "%06X", (unsigned)(c & 0xFFFFFF)); return b; }
static uint32_t parseHex(const char *s, uint32_t def) {
  if (!s) return def;
  if (*s == '#') s++;
  char *end; uint32_t v = strtoul(s, &end, 16);
  return end == s ? def : (v & 0xFFFFFF);
}

// Two shapes: named fields for the page, a short list for storage.
static void lookTo(JsonVariant v, const Look &l, bool pack) {
  if (pack) {
    JsonArray a = v.to<JsonArray>();
    a.add(l.effect); a.add(l.c1); a.add(l.c2); a.add(l.speed); a.add(l.bright); a.add(l.react); a.add(l.band);
    return;
  }
  JsonObject o = v.to<JsonObject>();
  o["effect"] = l.effect; o["c1"] = hex6(l.c1); o["c2"] = hex6(l.c2);
  o["speed"] = l.speed; o["bright"] = l.bright; o["react"] = l.react; o["band"] = l.band;
}
static void lookFrom(JsonVariantConst o, Look &l) {
  if (o.isNull()) return;
  if (o.is<JsonArrayConst>()) {
    if (o.size() < 7) return;
    l.effect = constrain((int)o[0], 0, FX_COUNT - 1);
    l.c1 = (uint32_t)o[1] & 0xFFFFFF; l.c2 = (uint32_t)o[2] & 0xFFFFFF;
    l.speed = constrain((int)o[3], 1, 100); l.bright = constrain((int)o[4], 1, 100);
    l.react = o[5]; l.band = constrain((int)o[6], 0, 3);
    return;
  }
  if (o["effect"].is<int>()) l.effect = constrain((int)o["effect"], 0, FX_COUNT - 1);
  if (o["c1"].is<const char *>()) l.c1 = parseHex(o["c1"], l.c1);
  if (o["c2"].is<const char *>()) l.c2 = parseHex(o["c2"], l.c2);
  if (o["speed"].is<int>()) l.speed = constrain((int)o["speed"], 1, 100);
  if (o["bright"].is<int>()) l.bright = constrain((int)o["bright"], 1, 100);
  if (o["react"].is<bool>()) l.react = o["react"];
  if (o["band"].is<int>()) l.band = constrain((int)o["band"], 0, 3);
}

static void toDoc(JsonDocument &d, bool store) {
  d["on"] = cfg.on; d["master"] = cfg.master; d["reverse"] = cfg.reverse; d["leds"] = cfg.leds; d["lit"] = cfg.lit;
  d["order"] = cfg.order; d["power"] = cfg.powerLimitMa; d["manual"] = cfg.manual;
  d["hold"] = cfg.completeHoldS; d["offMin"] = cfg.offAfterMin; d["mic"] = cfg.micGain;
  d["steps"] = cfg.steps; d["printerName"] = cfg.printerName;
  JsonObject ni = d["night"].to<JsonObject>(); char gx[7]; snprintf(gx, 7, "%06X", (unsigned)cfg.night.glow);
  ni["on"] = cfg.night.on; ni["auto"] = cfg.night.autoOn; ni["from"] = cfg.night.from; ni["to"] = cfg.night.to;
  ni["mode"] = cfg.night.mode; ni["bright"] = cfg.night.bright; ni["glow"] = String(gx); ni["alert"] = cfg.night.alert;
  if (store) ni["sched"] = cfg.night.sched;
  d["tz"] = cfg.tz;
  JsonObject sp = d["split"].to<JsonObject>(); char hx[3][7];
  sp["start"] = cfg.split.start; sp["tool"] = cfg.split.tool; sp["pre"] = cfg.split.pre; sp["centre"] = cfg.split.centre; sp["anim"] = cfg.split.anim;
  snprintf(hx[0], 7, "%06X", (unsigned)cfg.split.nozzle); snprintf(hx[1], 7, "%06X", (unsigned)cfg.split.bed); snprintf(hx[2], 7, "%06X", (unsigned)cfg.split.ready);
  sp["nozzle"] = String(hx[0]); sp["bed"] = String(hx[1]); sp["ready"] = String(hx[2]);
  lookTo(d["manualLook"].to<JsonVariant>(), cfg.manualLook, store);
  d["triple"] = cfg.triple;
  JsonArray ta = d["tripleLooks"].to<JsonArray>();
  for (int i = 0; i < 3; i++) lookTo(ta.add<JsonVariant>(), cfg.tripleLooks[i], store);
  JsonArray a = d["states"].to<JsonArray>();
  for (int i = 0; i < ST_COUNT; i++) lookTo(a.add<JsonVariant>(), cfg.states[i], store);
  d["ssid"] = cfg.ssid; d["host"] = cfg.host;
  d["printerHost"] = cfg.printerHost; d["printerPort"] = cfg.printerPort;
  if (store) d["pass"] = cfg.pass; else d["hasPass"] = cfg.pass.length() > 0;
}

String configToJson() {
  JsonDocument d; toDoc(d, false);
  String s; serializeJson(d, s); return s;
}

static void fromDoc(const JsonDocument &d);
bool configFromJson(const String &json) {
  JsonDocument d;
  if (deserializeJson(d, json)) return false;
  fromDoc(d);
  return true;
}

static void fromDoc(const JsonDocument &d) {
  if (d["on"].is<bool>()) cfg.on = d["on"];
  if (d["master"].is<int>()) cfg.master = constrain((int)d["master"], 1, 100);
  if (d["reverse"].is<bool>()) cfg.reverse = d["reverse"];
  if (d["leds"].is<int>()) cfg.leds = constrain((int)d["leds"], 1, MAX_LEDS);
  if (d["lit"].is<int>()) cfg.lit = constrain((int)d["lit"], 0, MAX_LEDS);
  if (d["order"].is<int>()) cfg.order = constrain((int)d["order"], 0, 5);
  if (d["power"].is<int>()) cfg.powerLimitMa = constrain((int)d["power"], 100, 2000);
  if (d["manual"].is<bool>()) cfg.manual = d["manual"];
  if (d["hold"].is<int>()) cfg.completeHoldS = constrain((int)d["hold"], 0, 3600);
  if (d["offMin"].is<int>()) cfg.offAfterMin = constrain((int)d["offMin"], 0, 1440);
  if (d["mic"].is<int>()) cfg.micGain = constrain((int)d["mic"], 1, 100);
  if (d["steps"].is<uint32_t>()) cfg.steps = d["steps"];
  JsonObjectConst ni = d["night"];
  if (ni["on"].is<bool>()) cfg.night.on = ni["on"];
  if (ni["sched"].is<bool>()) cfg.night.sched = ni["sched"];
  if (ni["auto"].is<bool>()) cfg.night.autoOn = ni["auto"];
  if (ni["from"].is<int>()) cfg.night.from = constrain((int)ni["from"], 0, 1439);
  if (ni["to"].is<int>()) cfg.night.to = constrain((int)ni["to"], 0, 1439);
  if (ni["mode"].is<int>()) cfg.night.mode = constrain((int)ni["mode"], 0, 2);
  if (ni["bright"].is<int>()) cfg.night.bright = constrain((int)ni["bright"], 1, 100);
  if (ni["glow"].is<const char *>()) cfg.night.glow = parseHex(ni["glow"], cfg.night.glow);
  if (ni["alert"].is<bool>()) cfg.night.alert = ni["alert"];
  if (d["tz"].is<const char *>()) cfg.tz = String((const char *)d["tz"]).substring(0, 48);
  JsonObjectConst sp = d["split"];
  if (sp["start"].is<bool>()) cfg.split.start = sp["start"];
  if (sp["tool"].is<bool>()) cfg.split.tool = sp["tool"];
  if (sp["pre"].is<bool>()) cfg.split.pre = sp["pre"];
  if (sp["centre"].is<bool>()) cfg.split.centre = sp["centre"];
  if (sp["anim"].is<int>()) cfg.split.anim = constrain((int)sp["anim"], 0, RA_COUNT - 1);
  if (sp["nozzle"].is<const char *>()) cfg.split.nozzle = parseHex(sp["nozzle"], cfg.split.nozzle);
  if (sp["bed"].is<const char *>()) cfg.split.bed = parseHex(sp["bed"], cfg.split.bed);
  if (sp["ready"].is<const char *>()) cfg.split.ready = parseHex(sp["ready"], cfg.split.ready);
  lookFrom(d["manualLook"], cfg.manualLook);
  if (d["triple"].is<bool>()) cfg.triple = d["triple"];
  JsonArrayConst ta = d["tripleLooks"];
  for (int i = 0; i < 3 && i < (int)ta.size(); i++) lookFrom(ta[i], cfg.tripleLooks[i]);
  JsonArrayConst a = d["states"];
  for (int i = 0; i < ST_COUNT && i < (int)a.size(); i++) lookFrom(a[i], cfg.states[i]);
  if (d["ssid"].is<const char *>()) cfg.ssid = (const char *)d["ssid"];
  if (d["pass"].is<const char *>()) cfg.pass = (const char *)d["pass"];
  if (d["host"].is<const char *>() && strlen(d["host"]) > 0) cfg.host = (const char *)d["host"];
  if (d["printerHost"].is<const char *>()) {
    String h = (const char *)d["printerHost"];
    if (h.length() == 0 || isPrivateIp(h)) cfg.printerHost = h;   // public addresses are ignored
  }
  if (d["printerName"].is<const char *>()) cfg.printerName = (const char *)d["printerName"];
  if (d["printerPort"].is<int>()) cfg.printerPort = constrain((int)d["printerPort"], 1, 65535);
}

// Copy Wi-Fi + printer settings from the stock firmware's storage (namespace app_nvs),
// so the light reconnects without setup. The stock data is left untouched.
static void importStock() {
  nvs_handle_t h;
  if (nvs_open("app_nvs", NVS_READONLY, &h) != ESP_OK) return;
  uint8_t buf[256]; size_t n = sizeof buf;
  if (nvs_get_blob(h, "wifi_info", buf, &n) == ESP_OK && n >= 97) {
    char s[34] = {0}, p[65] = {0};
    memcpy(s, buf, 32); memcpy(p, buf + 33, 64);
    if (s[0]) { cfg.ssid = s; cfg.pass = p; }
  }
  n = sizeof buf;
  if (nvs_get_blob(h, "moonraker_info", buf, &n) == ESP_OK && n >= 16) {
    char host[23] = {0}; memcpy(host, buf, 22);
    if (host[0]) cfg.printerHost = host;
  }
  nvs_close(h);
}

// Settings are kept as a small binary "cfg2". They used to be JSON text ("cfg"), about 1.2 KB in one piece, which stopped
// fitting: this storage is only 12 KB and is shared with the stock firmware's data and the Wi-Fi driver.
static bool loadPacked() {
  Preferences p;
  if (!p.begin("popx", true)) return false;
  size_t n = p.getBytesLength("cfg2");
  std::unique_ptr<uint8_t[]> b(n ? new uint8_t[n] : nullptr);
  bool ok = n && p.getBytes("cfg2", b.get(), n) == n;
  p.end();
  JsonDocument d;
  if (!ok || deserializeMsgPack(d, b.get(), n)) return false;
  fromDoc(d);
  return true;
}

bool configLoad() {
  configDefaults();
  if (loadPacked()) return true;
  Preferences p;
  p.begin("popx", true);
  String j = p.isKey("cfg") ? p.getString("cfg", "") : String();
  p.end();
  bool old = j.length() && configFromJson(j);
  if (!old) importStock();
  configSave();
  return old;
}

// false = it did not fit or did not read back the same; the last good copy is still there.
bool configSave() {
  JsonDocument d; toDoc(d, true);
  size_t n = measureMsgPack(d);
  std::unique_ptr<uint8_t[]> b(new uint8_t[n]), r(new uint8_t[n]);
  if (d.overflowed() || serializeMsgPack(d, b.get(), n) != n) return false;
  Preferences p;
  if (!p.begin("popx", false)) return false;
  bool ok = p.putBytes("cfg2", b.get(), n) == n && p.getBytesLength("cfg2") == n &&
            p.getBytes("cfg2", r.get(), n) == n && !memcmp(b.get(), r.get(), n);
  if (ok && p.isKey("cfg")) p.remove("cfg");   // the old text copy, only once the new one is safe
  p.end();
  return ok;
}

bool configReset() {
  Config old = cfg;
  configDefaults();
  cfg.ssid = old.ssid; cfg.pass = old.pass; cfg.host = old.host;
  cfg.printerHost = old.printerHost; cfg.printerPort = old.printerPort; cfg.printerName = old.printerName; cfg.tz = old.tz;
  if (configSave()) return true;
  cfg = old;
  return false;
}
