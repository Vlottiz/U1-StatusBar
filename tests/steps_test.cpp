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
  see("changes to T3", ST_TOOL, ST_PRINTING, .06, true, U("printing", 0, "extruder2", 60, 220, ",\"info\":{\"current_layer\":3,\"total_layer\":90}"));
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
  printf(bad ? "%d FAILED\n" : "all good\n", bad); return bad;
}
