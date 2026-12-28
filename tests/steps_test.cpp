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
  heat("print starts, no heater on yet (file already at 4%)", false, "printing", 22, 0, 22, 0, 22, 0, "extruder", 0, 0);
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
  see("almost done", ST_LAST, ST_PRINTING, .96, true, U("printing", 0, "extruder2", 60, 220, ",\"info\":{\"current_layer\":88,\"total_layer\":90}"));
  see("complete and hot", ST_COOL, ST_COMPLETE, 1, false, U("complete", 0, "extruder2", 58, 200, ""));
  see("cold again", -1, ST_COMPLETE, 1, false, U("complete", 0, "extruder2", 30, 35, ""));
  see("print two", -1, ST_PRINTING, .2, true, U("printing", 0, "extruder2", 60, 220, ",\"info\":{\"current_layer\":9}"), 9000);
  see("cancelled", ST_CANCEL, ST_IDLE, .2, false, U("cancelled", 0, "extruder2", 60, 220, ""));
  see("a minute later it cools", ST_COOL, ST_IDLE, .2, false, U("cancelled", 0, "extruder2", 50, 120, ""), 61000);
  see("error while homing", -1, ST_ERROR, 0, false, U("error", 1, "extruder", 60, 220, ""));
  see("other Klipper printer, layer unknown", -1, ST_PRINTING, .5, true, "{\"print_stats\":{\"state\":\"printing\",\"info\":{\"current_layer\":null}},\"machine_state_manager\":{},\"toolhead\":{\"extruder\":\"extruder\"},\"extruder\":{\"temperature\":210}}", 9000);
  heating();
  printf(bad ? "%d FAILED\n" : "all good\n", bad); return bad;
}
