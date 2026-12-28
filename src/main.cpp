#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Update.h>
#include <Wire.h>
#include <driver/i2s.h>
#include <ArduinoJson.h>
#include "config.h"
#include "effects.h"
#include "steps.h"
#include "moonraker.h"
#include "night.h"
#include <DNSServer.h>
#include "fx_list.h"
#include "web_assets.h"

static WebServer server(80);
static DNSServer dns;   // setup network only: sends every name to the bar, so phones open the setup page by themselves
static FxInputs fxin;
static PState pstate = ST_OFFLINE;
static bool printerLink = false;
static PState shownState = ST_OFFLINE;   // what the lights are showing: "complete" turns into "idle" after a while
static uint32_t completeAt = 0;
static uint32_t apSince = 0;
static bool previewActive = false;
static uint32_t previewUntil = 0;
static Look previewLook;
static bool apMode = false;
static bool rebootPending = false;
static uint32_t rebootAt = 0;
static bool micOk = false;
static bool demoOn = false;            // demo mode: step through the effects on its own
static uint8_t demoIdx = 0;
static uint32_t demoAt = 0, demoMs = 2000;
static float micBand[3] = {0, 0, 0};    // drums / instruments / cymbals from the microphone (loudness only)
static float feedBand[3] = {0, 0, 0};   // the same three numbers, sent by the music page
static uint32_t feedAt = 0;
static volatile int8_t stepNow = -1;    // what the printer is doing right now on top of its state (ST_HOMING and up), -1 = nothing special
static char orderFx[32] = "";           // effect asked for from G-code: M117 light <effect>
static SemaphoreHandle_t cfgMx;         // the printer task reads the address while the page or the search may change it

// ---------------- Microphone (ES8311 over I2C + I2S) ----------------
static bool es8311Write(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(0x18);
  Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}

static void micBegin() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);
  Wire.beginTransmission(0x18);
  if (Wire.endTransmission() != 0) return;   // codec not found

  // 4 MHz master clock for the codec from the LEDC peripheral (fs = 15625 Hz x 256)
  ledcSetup(1, 4000000, 1);
  ledcAttachPin(PIN_I2S_MCLK, 1);
  ledcWrite(1, 1);

  i2s_config_t ic = {};
  ic.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  ic.sample_rate = 15625;
  ic.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  ic.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  ic.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  ic.intr_alloc_flags = 0;
  ic.dma_buf_count = 4;
  ic.dma_buf_len = 128;
  if (i2s_driver_install(I2S_NUM_0, &ic, 0, NULL) != ESP_OK) return;
  i2s_pin_config_t pc = {};
  pc.mck_io_num = I2S_PIN_NO_CHANGE;
  pc.bck_io_num = PIN_I2S_BCK;
  pc.ws_io_num = PIN_I2S_WS;
  pc.data_out_num = PIN_I2S_DOUT;
  pc.data_in_num = PIN_I2S_DIN;
  i2s_set_pin(I2S_NUM_0, &pc);

  // ES8311: ADC path only
  es8311Write(0x00, 0x1F); delay(20);
  es8311Write(0x00, 0x00); es8311Write(0x00, 0x80);
  es8311Write(0x01, 0x3F);         // clocks on, MCLK from pin
  es8311Write(0x02, 0x00);         // pre-divider 1, multiplier x1
  es8311Write(0x03, 0x10);
  es8311Write(0x04, 0x20);
  es8311Write(0x05, 0x00);
  es8311Write(0x06, 0x03);
  es8311Write(0x07, 0x00);
  es8311Write(0x08, 0xFF);
  es8311Write(0x09, 0x0C);         // I2S 16 bit in
  es8311Write(0x0A, 0x0C);         // I2S 16 bit out
  es8311Write(0x0D, 0x01);         // power up analog
  es8311Write(0x0E, 0x02);
  es8311Write(0x12, 0x00);
  es8311Write(0x13, 0x10);
  es8311Write(0x1B, 0x0A);
  es8311Write(0x1C, 0x6A);
  es8311Write(0x14, 0x1A);         // analog mic, PGA gain
  es8311Write(0x16, 0x24);         // ADC gain
  es8311Write(0x17, 0xBF);         // ADC volume
  micOk = true;
}

// PRIVACY: the microphone is only used to measure how loud it is. Each block of samples is reduced to a single
// loudness number (fxin.sound) and overwritten by the next read. Audio is never stored, never written to flash,
// and never sent over the network. Nothing about the microphone is exposed on any web page or API.
static void micUpdate() {
  if (!micOk) return;
  static int16_t buf[128];
  size_t got = 0;
  if (i2s_read(I2S_NUM_0, buf, sizeof buf, &got, 0) != ESP_OK || got < 8) return;
  int n = got / 2; float sum = 0;
  for (int i = 0; i < n; i++) sum += (float)buf[i] * buf[i];
  float rms = sqrtf(sum / n);
  static float floorRms = 30;                       // tracks the room's background noise
  if (rms < floorRms) floorRms = rms; else floorRms += (rms - floorRms) * 0.003f;
  float gain = 0.0001f + cfg.micGain * 0.00007f;     // sensitivity slider
  float lvl = (rms - floorRms - 6) * gain; if (lvl < 0) lvl = 0; if (lvl > 1) lvl = 1;
  fxin.sound = fxin.sound * 0.6f + lvl * 0.4f;

  // Split the same block into three bands (bass < 250 Hz, mids to 2.5 kHz, highs above) and keep one loudness number for each.
  static float dc = 0, a1 = 0, a2 = 0, b1 = 0, b2 = 0, fl[3] = {10, 10, 10}, pk[3] = {200, 200, 200};
  float e[3] = {0, 0, 0};
  for (int i = 0; i < n; i++) {
    float x = buf[i]; dc += (x - dc) * 0.002f; x -= dc;
    a1 += 0.0956f * (x - a1); a2 += 0.0956f * (a1 - a2);
    b1 += 0.634f * (x - b1);  b2 += 0.634f * (b1 - b2);
    float bs = a2, md = b2 - a2, hi = x - b2;
    e[0] += bs * bs; e[1] += md * md; e[2] += hi * hi;
  }
  float span = 150.f * 50.f / fmaxf(5.f, (float)cfg.micGain);
  for (int k = 0; k < 3; k++) {
    float r = sqrtf(e[k] / n);
    if (r < fl[k]) fl[k] = r; else fl[k] += (r - fl[k]) * 0.0003f;
    pk[k] = fmaxf(r, pk[k] * 0.9995f);
    float l = (r - fl[k]) / fmaxf(pk[k] - fl[k], span); if (l < 0) l = 0; if (l > 1) l = 1;
    micBand[k] = l > micBand[k] ? micBand[k] * 0.3f + l * 0.7f : micBand[k] * 0.8f + l * 0.2f;
  }
}

// ---------------- Printer (Moonraker over HTTP) ----------------
// Local-only: this is the only place the firmware opens a connection (plus the local printer scan).
// Both are limited to private network addresses by isPrivateIp(), so nothing can reach the internet.
static volatile uint8_t heatScene = 0;     // see HeatWatch in steps.h
static volatile uint32_t heatReady = 0;
static uint32_t splitDemoAt = 0;          // "Play it on the bar"
static uint8_t splitNow = SP_NONE;
static volatile bool saveNeeded = false;   // the printer task found the right port; loop() writes it to flash
static char linkWhy[72] = "";              // why there is no link, for the Setup page

// No answer on the set port: look for one that works on the same address, every 5 seconds.
static void findPort(const String &host, uint16_t port, int code) {
  static uint32_t last = 0; static String lastHost; static uint16_t lastPort = 0;
  if (host == lastHost && port == lastPort && millis() - last < 5000) return;
  lastHost = host; lastPort = port;
  uint16_t p = mkFindPort(host, port, 1000);
  last = millis();
  if (p && p != port) {
    xSemaphoreTake(cfgMx, portMAX_DELAY);
    if (cfg.printerHost == host && cfg.printerPort == port) { cfg.printerPort = p; saveNeeded = true; }   // unless it was changed meanwhile
    xSemaphoreGive(cfgMx);
    linkWhy[0] = 0;
  }
  else if (p) strlcpy(linkWhy, "The printer answers, but Klipper is not ready yet", sizeof linkWhy);
  else if (code == 401 || code == 403) strlcpy(linkWhy, "The printer refuses the bar: it wants a login", sizeof linkWhy);
  else if (code == -100 || code > 0) snprintf(linkWhy, sizeof linkWhy, "Something answers on port %u, but not as a Klipper printer", port);
  else if (port == 7125 || port == 80) strlcpy(linkWhy, "No answer from this address on port 7125 or 80", sizeof linkWhy);
  else snprintf(linkWhy, sizeof linkWhy, "No answer from this address on port %u, 7125 or 80", port);
}

static void pollPrinter() {
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  xSemaphoreTake(cfgMx, portMAX_DELAY);
  String host = cfg.printerHost; uint16_t port = cfg.printerPort;
  xSemaphoreGive(cfgMx);
  if (WiFi.status() != WL_CONNECTED || host.length() == 0 || !isPrivateIp(host)) { printerLink = false; return; }

  JsonDocument d;
  int code = mkGet(host, port, "/printer/objects/query?print_stats&virtual_sdcard&heater_bed&extruder&extruder1&extruder2&extruder3"
                   "&webhooks&machine_state_manager&toolhead=extruder&display_status", d, 1000, 2000);
  if (code != 200) { printerLink = false; findPort(host, port, code); return; }
  linkWhy[0] = 0;
  clockSet(httpDate(mkDate), 1);
  JsonVariantConst s = d["result"]["status"];
  if (s.isNull()) { printerLink = false; return; }
  printerLink = true;

  const char *ps = s["print_stats"]["state"] | "standby";
  const char *wh = s["webhooks"]["state"] | "ready";
  fxin.progress = s["virtual_sdcard"]["progress"] | 0.f;

  static HeatWatch heat;
  // What will this print need? The printer reads it from the file. Known early, so a stop at 150 to probe the bed is not "full".
  static String file; static int asks = 0; static uint32_t askAt = 0;
  String fn = (const char *)(s["print_stats"]["filename"] | "");
  if (fn != file) { file = fn; asks = 0; askAt = 0; heat.want = 0; }
  if (!strcmp(ps, "printing") && !heat.begun && fn.length() && asks < 3 && (!asks || millis() - askAt > 4000)) {
    asks++; askAt = millis();
    String q;
    for (char ch : fn) { if (isalnum((uint8_t)ch) || strchr("-_./", ch)) q += ch; else { char x[4]; snprintf(x, 4, "%%%02X", (uint8_t)ch); q += x; } }
    JsonDocument m;
    if (mkGet(host, port, ("/server/files/metadata?filename=" + q).c_str(), m, 1000, 2000) == 200) { asks = 3; heat.want = m["result"]["first_layer_extr_temp"] | 0.f; }
  }
  heat.update(s, millis(), cfg.split.pre);
  fxin.nozzle = heat.nozzle; fxin.bed = heat.bed; heatScene = heat.scene; heatReady = heat.readyN;
  fxin.heat = heat.level;
  fxin.heating = heat.on;

  PState ns;
  if (strcmp(wh, "ready") != 0) ns = ST_ERROR;
  else if (!strcmp(ps, "error")) ns = ST_ERROR;
  else if (!strcmp(ps, "paused")) ns = ST_PAUSED;
  else if (!strcmp(ps, "printing")) ns = fxin.heating && !(cfg.split.tool && heat.scene == 2) ? ST_HEATING : ST_PRINTING;
  else if (!strcmp(ps, "complete")) ns = ST_COMPLETE;
  else ns = fxin.heating ? ST_HEATING : ST_IDLE;

  bool printing = !strcmp(ps, "printing"), paused = !strcmp(ps, "paused");
  static StepTracker steps;
  stepNow = steps.update(s, ns, fxin.progress, heat.anyOn, millis(), cfg.split.tool);
  if (stepNow == ST_COOL) fxin.heat = steps.hot;

  // M117 light <effect> anywhere in the G-code, M117 light auto to go back. Only while a print is on.
  const char *msg = s["display_status"]["message"] | "";
  if ((printing || paused) && !strncasecmp(msg, "light ", 6) && strcasecmp(msg + 6, "auto")) strlcpy(orderFx, msg + 6, sizeof orderFx); else orderFx[0] = 0;

  if (ns != pstate) {
    if (ns == ST_COMPLETE) completeAt = millis();
    pstate = ns;
  }
}

// ---------------- Printer scan (Moonraker across the local /24) ----------------
struct FoundPrinter { String ip, name; uint16_t port; };
static FoundPrinter found[8];
static volatile int foundN = 0, scanState = 0, scanDone = 0, workersLeft = 0;   // scanState: 0 idle, 1 scanning, 2 done
static SemaphoreHandle_t scanMx;
static IPAddress scanBase;

// A device that is on answers within a few ms, or in up to a few hundred when its Wi-Fi is napping.
static bool knock(IPAddress ip, uint16_t port) {
  WiFiClient c; bool ok = c.connect(ip, port, 350);
  c.stop(); return ok;
}

static void scanWorker(void *arg) {
  int w = (int)(intptr_t)arg;
  for (int h = 1 + w; h <= 254; h += 4) {
    IPAddress ip(scanBase[0], scanBase[1], scanBase[2], h);
    if (ip != WiFi.localIP()) {
      String host = ip.toString();
      for (uint16_t p : MK_PORTS) {
        if (!knock(ip, p) || !mkIs(host, p, 1000)) continue;
        String name = mkName(host, p);
        xSemaphoreTake(scanMx, portMAX_DELAY);
        if (foundN < 8) { found[foundN].ip = host; found[foundN].name = name; found[foundN].port = p; foundN++; }
        xSemaphoreGive(scanMx);
        break;
      }
    }
    scanDone = scanDone + 1;
  }
  xSemaphoreTake(scanMx, portMAX_DELAY);
  workersLeft = workersLeft - 1;
  if (workersLeft == 0) scanState = 2;
  xSemaphoreGive(scanMx);
  vTaskDelete(NULL);
}

static void startScan() {
  if (scanState == 1 || apMode || WiFi.status() != WL_CONNECTED || !isPrivateIp(WiFi.localIP().toString())) return;
  if (!scanMx) scanMx = xSemaphoreCreateMutex();
  foundN = 0; scanDone = 0; workersLeft = 4; scanState = 1;
  scanBase = WiFi.localIP();
  for (int w = 0; w < 4; w++) xTaskCreate(scanWorker, "scan", 6144, (void *)(intptr_t)w, 1, nullptr);
}

// ---------------- Finding the printer by itself ----------------
// No printer set: search, and take it if there is exactly one. Printer lost for 45 seconds: its address may have changed
// after a power cut, so search for the one with the same name. Never switches to a different printer by itself.
static void autoPrinter() {
  static uint32_t lostAt = 0, lastTry = 0; static bool mine = false;
  static char learnt[24] = "";   // address whose name we already know
  static uint32_t askedAt = 0;
  if (apMode || WiFi.status() != WL_CONNECTED) { lostAt = 0; lastTry = 0; return; }
  uint32_t now = millis();
  if (mine && scanState == 2) {
    mine = false;
    int hit = -1, hits = 0;
    xSemaphoreTake(scanMx, portMAX_DELAY);
    for (int i = 0; i < foundN; i++)
      if ((cfg.printerHost.length() == 0 || (cfg.printerName.length() && found[i].name == cfg.printerName))) { hit = i; hits++; }
    String ip = hits == 1 ? found[hit].ip : String(), nm = hits == 1 ? found[hit].name : String();
    uint16_t pt = hits == 1 ? found[hit].port : 0;
    xSemaphoreGive(scanMx);
    if (hits == 1 && !printerLink && ip != cfg.printerHost) {
      xSemaphoreTake(cfgMx, portMAX_DELAY);
      cfg.printerHost = ip; cfg.printerName = nm; cfg.printerPort = pt;
      xSemaphoreGive(cfgMx);
      if (nm.length()) strlcpy(learnt, ip.c_str(), sizeof learnt);
      configSave();
    }
  }
  if (printerLink) {
    lostAt = 0;
    if (cfg.printerHost != learnt && (!askedAt || now - askedAt > 60000)) {     // connected to an address for the first time: remember what the printer calls itself
      askedAt = now;
      String hn = mkName(cfg.printerHost, cfg.printerPort);
      if (hn.length()) strlcpy(learnt, cfg.printerHost.c_str(), sizeof learnt);
      if (hn.length() && cfg.printerName != hn) { cfg.printerName = hn; configSave(); }
    }
    return;
  }
  if (!lostAt) { lostAt = now; return; }
  bool none = cfg.printerHost.length() == 0;
  if (!none && !cfg.printerName.length()) return;          // never connected to it, so nothing to recognise it by
  if (scanState == 1 || now - lostAt < (none ? 4000UL : 45000UL)) return;
  if (lastTry && now - lastTry < 180000UL) return;          // a printer that is simply off: look every 3 minutes
  lastTry = now; mine = true; startScan();
}

// ---------------- Web ----------------
static void sendJson(const String &s) { server.send(200, "application/json", s); }

static void sendAsset(const char *type, const uint8_t *data, size_t len, bool cache) {
  server.sendHeader("Content-Encoding", "gzip");
  server.sendHeader("Cache-Control", cache ? "max-age=604800" : "no-cache");
  server.send_P(200, type, (const char *)data, len);
}

static void setupWeb() {
  // one page for everything; /quick and /music are the old addresses
  for (const char *u : {"/", "/quick", "/music"}) server.on(u, HTTP_GET, [] { sendAsset("text/html", INDEX_GZ, sizeof INDEX_GZ, false); });
  server.on("/fx.wasm", HTTP_GET, [] { sendAsset("application/wasm", FX_WASM_GZ, sizeof FX_WASM_GZ, true); });
  server.on("/manifest.json", HTTP_GET, [] { sendAsset("application/manifest+json", MANIFEST_GZ, sizeof MANIFEST_GZ, false); });
  server.on("/icon.svg", HTTP_GET, [] { sendAsset("image/svg+xml", ICON_GZ, sizeof ICON_GZ, true); });
  server.on("/api/bands", HTTP_POST, [] {
    int v[3];
    if (sscanf(server.arg("plain").c_str(), "%d,%d,%d", &v[0], &v[1], &v[2]) != 3) { server.send(400, "text/plain", "bad"); return; }
    for (int k = 0; k < 3; k++) feedBand[k] = constrain(v[k], 0, 255) / 255.f;
    feedAt = millis();
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/meta", HTTP_GET, [] {
    JsonDocument d;
    JsonArray e = d["effects"].to<JsonArray>(); 
    char h[8];
    for (int i = 0; i < FX_COUNT; i++) {   // [name, group, colour 1, colour 2, colours used, flashes fast, in the menus]
      const FxInfo &f = FX_LIST[i]; JsonArray a = e.add<JsonArray>();
      a.add(f.name); a.add(f.group);
      snprintf(h, sizeof h, "%06X", (unsigned)f.c1); a.add(String(h));
      snprintf(h, sizeof h, "%06X", (unsigned)f.c2); a.add(String(h));
      a.add(f.colours); a.add(f.flashy); a.add(f.enabled);
    }
    JsonArray s = d["states"].to<JsonArray>(); for (int i = 0; i < ST_COUNT; i++) s.add(stateName(i));
    String o; serializeJson(d, o); sendJson(o);
  });
  server.on("/api/demo", HTTP_POST, [] {
    JsonDocument d;
    if (deserializeJson(d, server.arg("plain"))) { server.send(400, "text/plain", "bad json"); return; }
    demoOn = d["on"] | false; splitDemoAt = 0;
    demoMs = constrain((int)(d["ms"] | 2000), 500, 60000);
    demoAt = 0;
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/frame", HTTP_GET, [] {
    uint8_t b[MAX_LEDS * 3]; int n = fxLastFrame(b);
    String s; s.reserve(n * 6 + 2); char h[8];
    for (int i = 0; i < n; i++) { snprintf(h, sizeof h, "%02x%02x%02x", b[i * 3], b[i * 3 + 1], b[i * 3 + 2]); s += h; }
    server.send(200, "text/plain", s);
  });
  server.on("/api/config", HTTP_GET, [] { sendJson(configToJson()); });
  server.on("/api/config", HTTP_POST, [] {
    String b = server.arg("plain");
    {
      JsonDocument chk;
      bool ok = !deserializeJson(chk, b);
      // choosing any look (effect, mode, printer state, three in one) ends demo mode
      if (ok && (!chk["manual"].isNull() || !chk["manualLook"].isNull() || !chk["triple"].isNull() || !chk["tripleLooks"].isNull() || !chk["states"].isNull())) demoOn = false;
      if (ok && chk["printerHost"].is<const char *>()) {
        String h = (const char *)chk["printerHost"];
        if (h.length() && !isPrivateIp(h)) { server.send(400, "text/plain", "local network addresses only"); return; }
      }
    }
    String oldPrinter = cfg.printerHost;
    NightCfg oldN = cfg.night;
    String oldHost = cfg.host, oldSsid = cfg.ssid, oldPass = cfg.pass;
    xSemaphoreTake(cfgMx, portMAX_DELAY);
    bool parsed = configFromJson(b);
    if (parsed && cfg.printerHost != oldPrinter) cfg.printerName = "";    // a different printer: learn its name again
    NightCfg &n = cfg.night;                 // new times count from now on, whatever the switch was
    if (n.autoOn && (!oldN.autoOn || n.from != oldN.from || n.to != oldN.to) && clockMinute() >= 0) n.sched = n.on = inNight(clockMinute(), n.from, n.to);
    xSemaphoreGive(cfgMx);
    if (!parsed) { server.send(400, "text/plain", "bad json"); return; }
    JsonDocument d; deserializeJson(d, b);
    // the pages send 1, not true: "| false" would read that as false
    bool saved = true;
    if (d["save"].as<bool>()) {
      saved = configSave();
      if (saved && (cfg.host != oldHost || cfg.ssid != oldSsid || cfg.pass != oldPass)) { rebootPending = true; rebootAt = millis() + 1200; }
    } else if (!d["live"].as<bool>()) saved = configSave();
    server.send(saved ? 200 : 500, "text/plain", saved ? "ok" : "could not save");
  });
  server.on("/api/preview", HTTP_POST, [] {
    JsonDocument d;
    if (deserializeJson(d, server.arg("plain"))) { server.send(400, "text/plain", "bad json"); return; }
    demoOn = false; splitDemoAt = 0;
    previewLook = cfg.manualLook;
    previewLook.effect = constrain((int)(d["effect"] | 0), 0, FX_COUNT - 1);
    previewLook.c1 = strtoul(d["c1"] | "FFFFFF", nullptr, 16);
    previewLook.c2 = strtoul(d["c2"] | "000000", nullptr, 16);
    previewLook.speed = constrain((int)(d["speed"] | 50), 1, 100);
    previewLook.bright = constrain((int)(d["bright"] | 80), 1, 100);
    previewLook.react = d["react"] | false;
    previewActive = true; previewUntil = millis() + 12000;
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/split", HTTP_POST, [] {      // play the warm-up and tool change once
    demoOn = false; previewActive = false; splitDemoAt = max(1UL, millis());
    server.send(200, "text/plain", "ok");
  });
  // the browser's time and time zone, sent when the page opens
  server.on("/api/time", HTTP_POST, [] {
    JsonDocument d; bool ok = !deserializeJson(d, server.arg("plain"));
    if (ok && d["tz"].is<const char *>() && cfg.tz != (const char *)d["tz"]) { cfg.tz = String((const char *)d["tz"]).substring(0, 48); clockZone(); ok = configSave(); }
    if (d["t"].is<uint32_t>()) clockSet(d["t"], 2);
    server.send(ok ? 200 : 500, "text/plain", ok ? "ok" : "could not save");
  });
  server.on("/api/scan", HTTP_POST, [] { startScan(); server.send(200, "text/plain", "ok"); });
  server.on("/api/scan", HTTP_GET, [] {
    JsonDocument d;
    d["state"] = (int)scanState; d["progress"] = scanDone / 254.0f;
    JsonArray a = d["list"].to<JsonArray>();
    if (scanMx) xSemaphoreTake(scanMx, portMAX_DELAY);
    for (int i = 0; i < foundN; i++) { JsonObject o = a.add<JsonObject>(); o["ip"] = found[i].ip; o["name"] = found[i].name.length() ? found[i].name : String("Printer"); o["port"] = found[i].port; }
    if (scanMx) xSemaphoreGive(scanMx);
    String o; serializeJson(d, o); sendJson(o);
  });
  // Wi-Fi networks in range, for the setup page. On the setup network this is the list made at start.
  server.on("/api/wifi", HTTP_POST, [] {
    if (!apMode && WiFi.scanComplete() != WIFI_SCAN_RUNNING) { WiFi.scanDelete(); WiFi.scanNetworks(true); }
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/wifi", HTTP_GET, [] {
    JsonDocument d; int n = WiFi.scanComplete();
    d["busy"] = n == WIFI_SCAN_RUNNING;
    JsonArray a = d["list"].to<JsonArray>();
    for (int i = 0; i < n && i < 24; i++) {
      JsonObject o = a.add<JsonObject>(); o["ssid"] = WiFi.SSID(i); o["rssi"] = WiFi.RSSI(i); o["open"] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    }
    String o; serializeJson(d, o); sendJson(o);
  });
  server.on("/api/status", HTTP_GET, [] {
    JsonDocument d;
    d["state"] = stateName(shownState == ST_OFFLINE ? ST_OFFLINE : pstate); d["shown"] = stateName(shownState); d["link"] = printerLink; d["progress"] = fxin.progress;
    d["ip"] = apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
    d["demo"] = demoOn ? effectName(demoIdx) : ""; d["ap"] = apMode; d["order"] = orderFx; d["night"] = cfg.night.on; d["clock"] = clockMinute(); d["split"] = splitNow; d["nozzle"] = fxin.nozzle; d["bed"] = fxin.bed; d["heat"] = fxin.heat; d["mic"] = micOk;
    d["printer"] = cfg.printerHost.length() > 0; d["port"] = cfg.printerPort; d["why"] = printerLink || !cfg.printerHost.length() ? "" : !isPrivateIp(cfg.printerHost) ? "Use the printer's IP address on your own network" : (const char *)linkWhy; d["heap"] = ESP.getFreeHeap(); d["fw"] = FW_VERSION;
    String o; serializeJson(d, o); sendJson(o);
  });
  server.on("/api/defaults", HTTP_POST, [] {
    demoOn = false; previewActive = false;
    bool ok = configReset();
    server.send(ok ? 200 : 500, "text/plain", ok ? "ok" : "could not save");
  });
  server.on("/api/reboot", HTTP_POST, [] { server.send(200, "text/plain", "ok"); rebootPending = true; rebootAt = millis() + 500; });

  server.on("/ota", HTTP_POST, [] {
    bool ok = !Update.hasError();
    server.send(ok ? 200 : 500, "text/plain", ok ? "ok" : "not a valid firmware file");
    if (ok) { rebootPending = true; rebootAt = millis() + 800; }
  }, [] {
    HTTPUpload &u = server.upload();
    if (u.status == UPLOAD_FILE_START) Update.begin(UPDATE_SIZE_UNKNOWN);
    else if (u.status == UPLOAD_FILE_WRITE) Update.write(u.buf, u.currentSize);
    else if (u.status == UPLOAD_FILE_END) Update.end(true);
    else if (u.status == UPLOAD_FILE_ABORTED) Update.abort();
  });
  server.onNotFound([] {
    if (apMode) { server.sendHeader("Location", "http://192.168.4.1/"); server.send(302, "text/plain", ""); }
    else server.send(404, "text/plain", "not found");
  });
  server.begin();
}

// ---------------- Wi-Fi ----------------
static uint32_t wifiTryAt = 0;   // not 0: trying the saved Wi-Fi from the setup network

static void startAp() {
  apMode = true;
  // One radio does both jobs. If the bar keeps looking for a router while it runs its own network, it leaves that network's
  // channel all the time and nobody can join. So: stop looking, list the networks once, then be an access point and nothing else.
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  delay(100);
  WiFi.scanNetworks();              // kept for the setup page
  WiFi.mode(WIFI_AP);
  apSince = millis();
  WiFi.softAP(FW_NAME "-Setup");
  dns.start(53, "*", WiFi.softAPIP());
}

static void wifiReady() {
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);              // it has a power cable, and without naps it answers faster
  MDNS.end(); MDNS.begin(cfg.host.c_str()); MDNS.addService("http", "tcp", 80);
}

// On the setup network with a saved Wi-Fi (the router starts slower than the bar after a power cut): try it again every
// 2 minutes, without a restart and only while nobody is using the setup page. The lights keep running.
static void apLoop() {
  dns.processNextRequest();
  if (WiFi.softAPgetStationNum() > 0 && !wifiTryAt) apSince = millis();
  if (!wifiTryAt) {
    if (cfg.ssid.length() == 0 || millis() - apSince < 120000UL) return;
    wifiTryAt = max(1UL, millis());
    WiFi.mode(WIFI_AP_STA);
    WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  } else if (WiFi.status() == WL_CONNECTED) {
    wifiTryAt = 0; apMode = false;
    dns.stop();
    WiFi.softAPdisconnect(true);
    wifiReady();
  } else if (millis() - wifiTryAt > 20000) {
    wifiTryAt = 0; apSince = millis();
    WiFi.disconnect();
    WiFi.mode(WIFI_AP);
  }
}

static void wifiBegin() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(cfg.host.c_str());
  if (cfg.ssid.length() == 0) { startAp(); return; }
  WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  uint32_t t0 = millis();
  Look wait; wait.effect = FX_MARQUEE; wait.c1 = 0x0040FF; wait.c2 = 0; wait.speed = 50; wait.bright = 60;
  fxSetLook(wait);
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 30000) { fxFrame(fxin); delay(16); }
  if (WiFi.status() != WL_CONNECTED) startAp();
  else wifiReady();
}

// ---------------- Main ----------------
static void printerTask(void *) {
  for (;;) { pollPrinter(); vTaskDelay(pdMS_TO_TICKS(100)); }
}

void setup() {
  cfgMx = xSemaphoreCreateMutex();
  configLoad();
  clockZone();
  fxBegin();
  micBegin();
  wifiBegin();
  setupWeb();
  xTaskCreate(printerTask, "printer", 10240, nullptr, 1, nullptr);   // network polling must never stall the lights
}

void loop() {
  server.handleClient();
  if (apMode) apLoop();
  if (rebootPending && millis() > rebootAt) ESP.restart();

  if (!apMode && WiFi.status() != WL_CONNECTED) {
    static uint32_t lastTry = 0;
    if (millis() - lastTry > 10000) { lastTry = millis(); WiFi.reconnect(); }
  }
  if (saveNeeded) { saveNeeded = false; configSave(); }
  if (nightTick(cfg.night, clockMinute())) configSave();
  autoPrinter();
  micUpdate();

  // One missed answer is normal. Ten seconds without any means the printer is off or gone.
  static uint32_t linkAt = 0; static bool linked = false;
  if (printerLink) { linkAt = millis(); linked = true; } else if (millis() - linkAt > 10000) linked = false;

  // complete -> idle after the hold time
  static AfterPrint after;
  PState shown = after.update(pstate, cfg.completeHoldS > 0 && millis() - completeAt > cfg.completeHoldS * 1000UL, stepNow == ST_COOL && (cfg.steps >> ST_COOL & 1));
  if (!linked) shown = cfg.printerHost.length() ? ST_OFFLINE : ST_IDLE;
  int8_t step = linked ? stepNow : -1;
  if (step == ST_COOL && shown == ST_COMPLETE) step = -1;               // let "complete" have its time first
  if (step >= 0 && (cfg.steps >> step & 1)) shown = (PState)step; else step = -1;

  shownState = shown;

  if (previewActive && millis() > previewUntil) previewActive = false;

  Look apLook; apLook.effect = FX_BREATHE; apLook.c1 = 0xFF8000; apLook.c2 = 0; apLook.speed = 60; apLook.bright = 60;
  const Look *chosen;
  if (previewActive) chosen = &previewLook;
  else if (apMode && !cfg.manual) chosen = &apLook;   // orange breathing = waiting for setup
  else if (cfg.manual) chosen = &cfg.manualLook;
  else chosen = &cfg.states[shown];
  // follow-printer mode: some minutes after a print finishes, turn the light off; the next print wakes it
  Look offLook; offLook.effect = FX_OFF; offLook.c1 = 0; offLook.c2 = 0; offLook.speed = 50; offLook.bright = 100;
  if (linked && !previewActive && !apMode && !cfg.manual && !demoOn && cfg.offAfterMin > 0 && pstate == ST_COMPLETE &&
      millis() - completeAt > cfg.offAfterMin * 60000UL) chosen = &offLook;
  Look orderLook;
  if (orderFx[0] && linked && !previewActive && !apMode && !cfg.manual && !demoOn) {
    for (int i = 0; i < FX_COUNT; i++) if (!strcasecmp(orderFx, effectName(i))) {
      orderLook.effect = i; orderLook.c1 = effectColor(i, 0); orderLook.c2 = effectColor(i, 1); orderLook.speed = 50; orderLook.bright = 100;
      chosen = &orderLook;
    }
  }
  // ---- night ----
  Look glowLook; glowLook.effect = FX_SOLID; glowLook.c1 = cfg.night.glow; glowLook.c2 = 0; glowLook.speed = 50; glowLook.bright = 100;
  bool tryOut = previewActive || demoOn || splitDemoAt || apMode;            // things you ask for on the page show at full strength
  bool calm = cfg.night.on && !tryOut;
  bool alarm = cfg.night.alert && !cfg.manual && linked && (shown == ST_ERROR || shown == ST_PAUSED || shown == ST_RUNOUT);
  bool hush = calm && cfg.night.mode != NM_DIM && !alarm;
  if (hush && cfg.night.mode == NM_GLOW) chosen = &glowLook;
  fxNight(!calm ? -1 : hush && cfg.night.mode == NM_OFF ? 0 : cfg.night.bright / 100.f, tryOut);
  Look demoLook;
  if (demoOn) {
    if (demoAt == 0 || millis() - demoAt >= demoMs) {
      do { demoIdx = (demoIdx + 1) % FX_COUNT; }
      while (!effectEnabled(demoIdx) || demoIdx == FX_OFF || demoIdx == FX_SOLID || demoIdx == FX_PROGRESS || demoIdx == FX_SOUND || demoIdx == FX_BAND);
      demoAt = millis();
    }
    demoLook.effect = demoIdx; demoLook.c1 = effectColor(demoIdx, 0); demoLook.c2 = effectColor(demoIdx, 1);
    demoLook.speed = 50; demoLook.bright = 100;
    chosen = &demoLook;
  }
  // ---- split bar ----
  static uint32_t seenReady = 0, readyAt = 0;
  if (heatReady != seenReady) { seenReady = heatReady; readyAt = max(1UL, millis()); }
  if (readyAt && millis() - readyAt > (uint32_t)(READY_S * 1000)) readyAt = 0;
  FxInputs live = fxin;
  splitNow = SP_NONE;
  bool showing = splitDemoAt != 0;
  if (showing && !fxSplitDemo((millis() - splitDemoAt) / 1000.f, splitNow, live.nozzle, live.bed)) { splitDemoAt = 0; showing = false; }
  if (!showing) {
    splitNow = SP_NONE;
    bool busy = step >= ST_HOMING && step <= ST_CALIB;    // a step with its own light goes first
    if (linked && chosen == &cfg.states[shown] && (pstate == ST_HEATING || pstate == ST_PRINTING)) {
      if (cfg.split.start && readyAt) splitNow = SP_READY;
      else if (cfg.split.start && heatScene == 1 && !busy) splitNow = SP_START;
      else if (cfg.split.tool && heatScene == 2 && !busy) splitNow = SP_TOOL;
    }
  }
  if (splitNow == SP_START || splitNow == SP_READY || showing) shown = ST_PRINTING;   // what comes out from under it
  if (splitNow != SP_NONE || showing) chosen = &cfg.states[shown];
  bool trio = !(hush && cfg.night.mode == NM_GLOW) && !showing && !demoOn && !previewActive && cfg.manual && cfg.triple;
  // Effects that follow a print get told what the printer is doing. Not in demo mode or a preview, and an effect that is
  // always on does not sit in "done" after a print.
  bool follows = chosen == &cfg.states[shown], always = trio || chosen == &cfg.manualLook;
  fxin.live = 0;
  if (linked && (follows || always)) {
    if (pstate == ST_HEATING) fxin.live = 1;
    else if (pstate == ST_PRINTING) fxin.live = 2;
    else if (pstate == ST_COMPLETE && follows) fxin.live = 3;
    if (follows && step == ST_COOL) fxin.live = 1;                       // heat = what is left of it
  }
  if (showing || splitNow != SP_NONE) fxin.live = 2;
  live.live = fxin.live;
  if (trio) fxSetTriple(cfg.tripleLooks); else fxSetLook(*chosen, fxin.live);
  fxSplit(splitNow);
  live.soundMod = !trio && splitNow == SP_NONE && chosen->react && chosen->effect != FX_SOUND;

  bool feed = millis() - feedAt < 1500;   // a song is being sent from the music page: use it instead of the microphone
  live.bass = feed ? feedBand[0] : micBand[0];
  live.mid  = feed ? feedBand[1] : micBand[1];
  live.high = feed ? feedBand[2] : micBand[2];

  static uint32_t lastFx = 0;
  if (millis() - lastFx >= 16) { lastFx = millis(); fxFrame(live); }
}
