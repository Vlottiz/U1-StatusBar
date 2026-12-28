// A print on a Snapmaker U1, told step by step.  Run: sh tests/run.sh
#include "steps.h"
uint32_t g_now = 0;
#include <stdio.h>
static int bad = 0; static uint32_t now = 100000; static StepTracker T;
static const char *N[] = {"offline","idle","heating","printing","paused","complete","error","homing","level","clean","load","unload","calib","tool","first","last","runout","cancel","cool"};
static void see(const char *what, int want, PState st, float prog, bool heat, const char *json, uint32_t dt = 1000) {
  now += dt; JsonDocument d; if (deserializeJson(d, json)) { printf("BAD JSON %s\n", what); bad++; return; }
  int got = T.update(d.as<JsonVariantConst>(), st, prog, heat, now);
  bool ok = got == want; bad += !ok; printf("%s %-46s %s\n", ok ? "ok  " : "FAIL", what, got < 0 ? "-" : N[got]);
}
#define U(ps, act, tool, bed, noz, extra) "{\"print_stats\":{\"state\":\"" ps "\"" extra "},\"machine_state_manager\":{\"main_state\":1,\"action_code\":" #act "},\"toolhead\":{\"extruder\":\"" tool "\"},\"heater_bed\":{\"temperature\":" #bed "},\"extruder\":{\"temperature\":" #noz "}}"
static HeatWatch W;
// bed and two nozzles as temperature/target, tool in use, layer, filament used
static void heat(const char *what, bool want, const char *st, int bed, int bedT, int n0, int t0, int n1, int t1, const char *tool, int layer, int used, int act = 0, uint32_t dt = 6000) {
  now += dt; char j[600];
  snprintf(j, sizeof j, "{\"print_stats\":{\"state\":\"%s\",\"filament_used\":%d,\"info\":{\"current_layer\":%d}},\"virtual_sdcard\":{\"progress\":0.04},\"machine_state_manager\":{\"action_code\":%d},\"toolhead\":{\"extruder\":\"%s\"},"
    "\"heater_bed\":{\"temperature\":%d,\"target\":%d},\"extruder\":{\"temperature\":%d,\"target\":%d},\"extruder1\":{\"temperature\":%d,\"target\":%d}}", st, used, layer, act, tool, bed, bedT, n0, t0, n1, t1);
  JsonDocument d; deserializeJson(d, j); W.update(d.as<JsonVariantConst>(), now);
  bool ok = W.on == want; bad += !ok; printf("%s heat: %-46s %s %.2f\n", ok ? "ok  " : "FAIL", what, W.on ? "HEATING" : "-", W.level);
}
static void heating() {
  heat("idle", false, "standby", 22, 0, 22, 0, 22, 0, "extruder", 0, 0);
  heat("print starts, no heater on yet (file already at 4%)", true, "printing", 22, 0, 22, 0, 22, 0, "extruder", 0, 0);
  heat("bed on", true, "printing", 23, 60, 22, 0, 22, 0, "extruder", 0, 0);
  heat("bed nearly there", true, "printing", 56, 60, 22, 0, 22, 0, "extruder", 0, 0);
  heat("bed done, 1 s later: bridged", true, "printing", 60, 60, 22, 0, 22, 0, "extruder", 0, 0, 0, 1000);
  heat("nozzle on", true, "printing", 60, 60, 80, 220, 22, 0, "extruder", 0, 0);
  heat("nozzle at temperature, layer 1", false, "printing", 60, 60, 220, 220, 22, 0, "extruder", 1, 20, 0, 1000);
  heat("small dip while printing", false, "printing", 59, 60, 216, 220, 22, 0, "extruder", 5, 900);
  heat("next tool warms up in the background", false, "printing", 60, 60, 220, 220, 90, 230, "extruder", 5, 900);
  heat("bed raised after layer 1", false, "printing", 60, 70, 220, 220, 90, 230, "extruder", 5, 900);
  heat("changed to a tool that is still cold", true, "printing", 60, 60, 150, 150, 170, 230, "extruder1", 6, 950);
  heat("that tool is ready", false, "printing", 60, 60, 150, 150, 229, 230, "extruder1", 6, 950, 0, 1000);
  heat("complete", false, "complete", 60, 0, 150, 0, 229, 0, "extruder1", 90, 9000);
  heat("second print, nozzle colder than wanted", true, "printing", 55, 60, 120, 220, 100, 0, "extruder", 0, 0);
  heat("cancelled", false, "cancelled", 55, 0, 120, 0, 100, 0, "extruder", 0, 0);
  heat("preheating by hand", true, "standby", 30, 60, 22, 0, 22, 0, "extruder", 0, 0);
  heat("U1 warms the chamber", true, "printing", 60, 60, 220, 220, 22, 0, "extruder", 0, 0, 3);
  heat("printer without layer numbers, printing", false, "printing", 60, 60, 220, 220, 22, 0, "extruder", 0, 400, 0, 1000);
}
static void scene(const char *what, int want, int readyWant, float nz, float bd, const char *st, int bed, int bedT, int n0, int t0, int n1, int t1, const char *tool, int layer, int used, uint32_t dt = 1000) {
  bool dummy = W.on; (void)dummy;
  now += dt; JsonDocument d; JsonObject s = d.to<JsonObject>();
  s["print_stats"]["state"] = st; s["print_stats"]["filament_used"] = used; s["print_stats"]["info"]["current_layer"] = layer; s["toolhead"]["extruder"] = tool;
  s["heater_bed"]["temperature"] = bed; s["heater_bed"]["target"] = bedT; s["extruder"]["temperature"] = n0; s["extruder"]["target"] = t0; s["extruder1"]["temperature"] = n1; s["extruder1"]["target"] = t1;
  W.update(d.as<JsonVariantConst>(), now);
  bool ok = W.scene == want && (int)W.readyN == readyWant && (nz < 0 || fabsf(W.nozzle - nz) < 0.03f) && (bd < 0 || fabsf(W.bed - bd) < 0.03f); bad += !ok;
  printf("%s split: %-45s scene %d ready %u nozzle %.2f bed %.2f\n", ok ? "ok  " : "FAIL", what, W.scene, (unsigned)W.readyN, W.nozzle, W.bed);
}
static void splitBar() {
  W = HeatWatch();
  scene("idle", 0, 0, -1, -1, "standby", 20, 0, 20, 0, 20, 0, "extruder", 0, 0);
  scene("print starts: both empty", 1, 0, 0, 0, "printing", 20, 0, 20, 0, 20, 0, "extruder", 0, 0);
  scene("bed at 40 of 60", 1, 0, 0, .43, "printing", 40, 60, 20, 0, 20, 0, "extruder", 0, 0);
  scene("bed at 57 of 60 is not full", 1, 0, 0, .91, "printing", 57, 60, 20, 0, 20, 0, "extruder", 0, 0);
  scene("bed at 58", 1, 0, 0, .94, "printing", 58, 60, 20, 0, 20, 0, "extruder", 0, 0);
  W.want = 220;
  scene("nozzle at 150 for probing, the file says 220", 1, 0, .64, 1, "printing", 60, 60, 150, 150, 20, 0, "extruder", 0, 0);
  W.want = 0;
  scene("the same, file unknown", 1, 0, 1, 1, "printing", 60, 60, 150, 150, 20, 0, "extruder", 0, 0);
  scene("still probing 30 s later: no ready yet", 1, 0, 1, 1, "printing", 60, 60, 150, 150, 20, 0, "extruder", 0, 0, 30000);
  scene("nozzle on to 220, now at 180", 1, 0, .79, 1, "printing", 60, 60, 180, 220, 20, 0, "extruder", 0, 0);
  scene("217 of 220 is not there", 1, 0, .985, 1, "printing", 60, 60, 217, 220, 20, 0, "extruder", 0, 0);
  scene("both there: ready, once", 0, 1, -1, 1, "printing", 60, 60, 219, 220, 20, 0, "extruder", 0, 0);
  scene("purging", 0, 1, -1, 1, "printing", 60, 60, 220, 220, 20, 0, "extruder", 0, 50);
  scene("layer 1", 0, 1, -1, 1, "printing", 60, 60, 220, 220, 20, 0, "extruder", 1, 80);
  scene("next nozzle warms up in the background", 2, 1, 0, 1, "printing", 60, 60, 220, 220, 20, 220, "extruder", 3, 900);
  scene("halfway", 2, 1, .5, 1, "printing", 60, 60, 220, 220, 122, 220, "extruder", 3, 900);
  scene("tools change while it is nearly hot", 2, 1, .856, 1, "printing", 60, 60, 220, 150, 192, 220, "extruder1", 3, 900);
  scene("hot: stays 4 s from the change", 2, 1, 1, 1, "printing", 60, 60, 200, 150, 220, 220, "extruder1", 3, 900);
  scene("back to printing", 0, 1, -1, 1, "printing", 60, 60, 160, 150, 220, 220, "extruder1", 3, 900, 4000);
  scene("change to a nozzle that is hot already", 2, 1, 1, 1, "printing", 60, 60, 220, 220, 220, 220, "extruder", 4, 1200);
  scene("over", 0, 1, -1, 1, "printing", 60, 60, 220, 220, 220, 220, "extruder", 4, 1200, 5000);
  scene("nozzle parked at 150 is not a tool change", 0, 1, -1, 1, "printing", 60, 60, 220, 220, 100, 150, "extruder", 4, 1300);
  scene("paused", 0, 1, -1, 1, "paused", 60, 60, 100, 0, 100, 150, "extruder", 4, 1300);
  scene("resumed, nozzle has to warm up again", 2, 1, -1, 1, "printing", 60, 60, 100, 220, 100, 150, "extruder", 4, 1300);
  scene("complete", 0, 1, -1, 0, "complete", 60, 0, 220, 0, 100, 0, "extruder", 90, 9000);
  scene("second print on a warm printer", 1, 1, .49, .71, "printing", 50, 60, 120, 220, 90, 0, "extruder", 0, 0);
  scene("ready again", 0, 2, -1, 1, "printing", 60, 60, 220, 220, 90, 0, "extruder", 0, 0);
  W = HeatWatch();
  scene("bar restarts in the middle of a print: nothing", 0, 0, -1, 1, "printing", 60, 60, 220, 220, 20, 0, "extruder", 40, 5000);
  W = HeatWatch();
  scene("nearly", 1, 0, .90, 1, "printing", 60, 60, 200, 220, 20, 0, "extruder", 0, 0);
  scene("heater settles at 218 of 220", 1, 0, .99, 1, "printing", 60, 60, 218, 220, 20, 0, "extruder", 0, 0);
  scene("that is ready after 8 s", 0, 1, -1, 1, "printing", 60, 60, 218, 220, 20, 0, "extruder", 0, 0, 9000);
  W = HeatWatch();
  scene("cold bed print", 1, 0, -1, 0, "printing", 20, 0, 60, 220, 20, 0, "extruder", 0, 0);
  scene("nozzle hot, maybe the bed is next", 1, 0, 1, 0, "printing", 20, 0, 220, 220, 20, 0, "extruder", 0, 0);
  scene("no bed heat after 3 s: ready", 0, 1, -1, 0, "printing", 20, 0, 220, 220, 20, 0, "extruder", 0, 0, 3500);
}
// The start of a real U1 file (Orca, PLA, nozzle 2): purge at 220, clean and probe at 130 to 170, then 220 for the print.
static void prep(const char *what, int want, int readyWant, float nz, int bed, int n, int t, int layer, int used, int total = 240, int act = 0, uint32_t dt = 9000) {
  now += dt; JsonDocument d; JsonObject s = d.to<JsonObject>();
  s["print_stats"]["state"] = "printing"; s["print_stats"]["filament_used"] = used; s["print_stats"]["info"]["current_layer"] = layer;
  if (total) s["print_stats"]["info"]["total_layer"] = total;
  s["machine_state_manager"]["action_code"] = act; s["toolhead"]["extruder"] = "extruder1";
  s["heater_bed"]["temperature"] = bed; s["heater_bed"]["target"] = 65; s["extruder1"]["temperature"] = n; s["extruder1"]["target"] = t;
  W.update(d.as<JsonVariantConst>(), now);
  bool ok = W.scene == want && (int)W.readyN == readyWant && (nz < 0 || fabsf(W.nozzle - nz) < 0.03f) && W.on == (want == 1); bad += !ok;
  printf("%s real file: %-41s scene %d ready %u nozzle %.2f bed %.2f\n", ok ? "ok  " : "FAIL", what, W.scene, (unsigned)W.readyN, W.nozzle, W.bed);
}
static void realFile() {
  W = HeatWatch(); W.want = 220;
  prep("bed on, nozzle to 140", 1, 0, .24, 30, 72, 140, 0, 0);
  prep("nozzle to 220 for the purge", 1, 0, .64, 60, 150, 220, 0, 0);
  prep("220 and bed 65: only the purge", 1, 0, 1, 65, 220, 220, 0, 5);
  prep("purging", 1, 0, 1, 65, 220, 220, 0, 25, 240, 134);
  prep("a long purge or flow test", 1, 0, 1, 65, 220, 220, 0, 700, 240, 320);
  prep("the photo: 168 of 170, bed 65, layer 0", 1, 0, .73, 65, 168, 170, 0, 25);
  prep("cools to 130 to probe", 1, 0, .54, 65, 130, 130, 0, 25);
  prep("bed mesh", 1, 0, .54, 65, 130, 130, 0, 25, 240, 256);
  prep("220 for the print", 1, 0, .74, 65, 170, 220, 0, 25);
  prep("purge line", 1, 0, 1, 65, 220, 220, 0, 40);
  prep("layer 1: ready, once", 0, 1, -1, 65, 220, 220, 1, 40);
  prep("layer 2", 0, 1, -1, 65, 220, 220, 2, 300);
  W = HeatWatch(); W.want = 220;
  prep("file without layers: warming up", 1, 0, .64, 65, 150, 220, 0, 0, 0);
  prep("same, 220: purge looks ready", 0, 1, -1, 65, 220, 220, 0, 5, 0);
  prep("same, down to 130: back to heating", 1, 1, .54, 65, 130, 130, 0, 25, 0);
  W = HeatWatch(); W.want = 220;
  prep("total but never a layer number: warming", 1, 0, 1, 65, 220, 220, 0, 100);
  prep("does not stay in heating for ever", 0, 1, -1, 65, 220, 220, 0, 3100);
}
static void cool(const char *what, bool want, int bed, int n0, int n3, bool heaters = false) {
  char j[400]; snprintf(j, sizeof j, "{\"print_stats\":{\"state\":\"complete\"},\"toolhead\":{\"extruder\":\"extruder\"},\"heater_bed\":{\"temperature\":%d},\"extruder\":{\"temperature\":%d},\"extruder3\":{\"temperature\":%d}}", bed, n0, n3);
  JsonDocument d; deserializeJson(d, j); now += 9000; bool got = T.update(d.as<JsonVariantConst>(), ST_COMPLETE, 1, heaters, now) == ST_COOL;
  bad += got != want; printf("%s cooling: %-43s %s\n", got == want ? "ok  " : "FAIL", what, got ? "COOLING" : "-");
}
static void after(const char *what, PState want, AfterPrint &a, PState st, bool held, bool c) {
  PState got = a.update(st, held, c); bad += got != want; printf("%s after: %-45s %s\n", got == want ? "ok  " : "FAIL", what, N[got]);
}
static void cooling() {
  T = StepTracker();
  cool("bed 60, nozzle 200", true, 60, 200, 30);
  cool("bed 44, nozzle 61", true, 44, 61, 30);
  cool("bed 46, nozzle 59", true, 46, 59, 30);
  cool("a parked nozzle still at 80", true, 44, 50, 80);
  cool("bed 44, nozzle 59: done", false, 44, 59, 30);
  cool("wobbles to 45.x: stays done", false, 46, 59, 30);
  cool("the photo, 33 and 36", false, 36, 33, 30);
  cool("heaters on again", false, 60, 200, 30, true);
  cool("and off: cooling again", true, 60, 200, 30);
  AfterPrint a;
  after("printing", ST_PRINTING, a, ST_PRINTING, true, false);
  after("complete, hot", ST_COMPLETE, a, ST_COMPLETE, false, true);
  after("its time is over", ST_COOL, a, ST_COMPLETE, true, true);
  after("cooled down", ST_COMPLETE, a, ST_COMPLETE, true, false);
  after("cleared on the printer", ST_IDLE, a, ST_IDLE, true, false);
  after("no cooling light: idle", ST_IDLE, a, ST_COMPLETE, true, false);
}
int main() {
  see("standing cold", -1, ST_IDLE, 0, false, U("standby", 0, "extruder", 22, 22, ""));
  see("homing", ST_HOMING, ST_PRINTING, 0, true, U("printing", 1, "extruder", 30, 30, ""));
  see("half a second between steps keeps homing", ST_HOMING, ST_PRINTING, 0, true, U("printing", 0, "extruder", 30, 30, ""), 500);
  see("bed detection", ST_LEVEL, ST_PRINTING, 0, true, U("printing", 136, "extruder", 60, 140, ""));
  see("bed preheating is plain heating", -1, ST_HEATING, 0, true, U("printing", 257, "extruder", 40, 40, ""), 3000);
  see("bed leveling", ST_LEVEL, ST_PRINTING, 0, true, U("printing", 256, "extruder", 60, 140, ""));
  see("flow calibration T2", ST_CALIB, ST_PRINTING, 0, true, U("printing", 321, "extruder1", 60, 220, ""));
  see("first layer", ST_FIRST, ST_PRINTING, .02, true, U("printing", 0, "extruder1", 60, 220, ",\"info\":{\"current_layer\":1,\"total_layer\":90}"), 6000);
  see("layer 2", -1, ST_PRINTING, .05, true, U("printing", 0, "extruder1", 60, 220, ",\"info\":{\"current_layer\":2,\"total_layer\":90}"), 3000);
  see("changes to T3", ST_TOOL, ST_PRINTING, .06, true, U("printing", 0, "extruder2", 60, 220, ",\"filament_used\":900,\"info\":{\"current_layer\":3,\"total_layer\":90}"));
  see("5 s later it is over", -1, ST_PRINTING, .06, true, U("printing", 0, "extruder2", 60, 220, ",\"info\":{\"current_layer\":3,\"total_layer\":90}"), 7100);
  see("runs out", ST_RUNOUT, ST_PAUSED, .3, true, U("paused", 0, "extruder2", 60, 220, ",\"exception\":{\"message\":\"e2_filament runout\"}"));
  see("loading a new spool", ST_LOAD, ST_PAUSED, .3, true, U("paused", 133, "extruder2", 60, 220, ",\"exception\":{\"message\":\"e2_filament runout\"}"));
  see("paused by hand", -1, ST_PAUSED, .3, true, U("paused", 0, "extruder2", 60, 220, ",\"exception\":{}"));
  see("last 5%: still just printing", -1, ST_PRINTING, .96, true, U("printing", 0, "extruder2", 60, 220, ",\"info\":{\"current_layer\":88,\"total_layer\":90}"));
  see("complete and hot", ST_COOL, ST_COMPLETE, 1, false, U("complete", 0, "extruder2", 58, 200, ""));
  see("cold again", -1, ST_COMPLETE, 1, false, U("complete", 0, "extruder2", 30, 35, ""));
  see("print two", -1, ST_PRINTING, .2, true, U("printing", 0, "extruder2", 60, 220, ",\"info\":{\"current_layer\":9}"), 9000);
  see("cancelled", ST_CANCEL, ST_IDLE, .2, false, U("cancelled", 0, "extruder2", 60, 220, ""));
  see("a minute later it cools", ST_COOL, ST_IDLE, .2, false, U("cancelled", 0, "extruder2", 50, 120, ""), 61000);
  see("error while homing", -1, ST_ERROR, 0, false, U("error", 1, "extruder", 60, 220, ""));
  see("other Klipper printer, layer unknown", -1, ST_PRINTING, .5, true, "{\"print_stats\":{\"state\":\"printing\",\"info\":{\"current_layer\":null}},\"machine_state_manager\":{},\"toolhead\":{\"extruder\":\"extruder\"},\"extruder\":{\"temperature\":210}}", 9000);
  heating();
  splitBar();
  realFile();
  cooling();
  printf(bad ? "%d FAILED\n" : "all good\n", bad); return bad;
}
