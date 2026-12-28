#pragma once
#include <ArduinoJson.h>
#include "config.h"

// What the U1 says it is doing (machine_state_manager, from Snapmaker's own Klipper). Other printers do not have it and report 0.
static int stepFromAction(int a) {
  if (a == 1 || a == 832) return ST_HOMING;
  if (a == 2 || a == 136 || a == 256 || a == 258 || (a >= 512 && a <= 515)) return ST_LEVEL;
  if ((a >= 192 && a <= 195) || a == 200) return ST_CLEAN;
  if (a == 131 || a == 133 || a == 134 || a == 576 || a == 704) return ST_LOAD;
  if (a == 135 || a == 640) return ST_UNLOAD;
  if ((a >= 196 && a <= 199) || (a >= 320 && a <= 323) || a == 384 || (a >= 768 && a <= 770) || a == 896) return ST_CALIB;
  if (a == 201) return ST_COOL;
  return -1;
}

// Is the printer waiting for heat? Goes by the temperatures, not by the position in the file: Orca puts pictures at the top
// of a file, so a print can be a few percent in before the first heater is switched on.
struct HeatWatch {
  bool on = false, anyOn = false;
  float level = 1;          // how far along, 0..1
  bool begun = false;       // the print itself has started. From then on only the nozzle in use counts:
                            // the printer warms up the next tool in the background and may raise the bed without waiting
  uint32_t lastAt = 0;

  void update(JsonVariantConst s, uint32_t now) {
    static const char *H[] = {"heater_bed", "extruder", "extruder1", "extruder2", "extruder3"};
    const char *ps = s["print_stats"]["state"] | "standby", *tool = s["toolhead"]["extruder"] | "extruder";
    bool printing = !strcmp(ps, "printing");
    if (!printing && strcmp(ps, "paused")) begun = false;
    bool cold = false, needed = false; int n = 0; float sum = 0; anyOn = false;
    for (const char *h : H) {
      float tgt = s[h]["target"] | 0.f, tmp = s[h]["temperature"] | 0.f;
      if (tgt < 1) continue;
      anyOn = true;
      bool low = tmp < tgt - (on ? 3 : 6);                    // two limits, or it would flicker around the target
      if (low && (h == H[0] || !strcmp(h, tool))) needed = true;
      if (begun && strcmp(h, tool)) continue;
      if (low) cold = true;
      sum += constrain(tmp / tgt, 0.f, 1.f); n++;
    }
    if (printing && !needed && ((int)(s["print_stats"]["info"]["current_layer"] | 0) >= 1 || (float)(s["print_stats"]["filament_used"] | 0.f) > 300)) {
      if (!begun) lastAt = 0;
      begun = true;
    }
    int act = s["machine_state_manager"]["action_code"] | 0;
    if (act == 3 || act == 257) cold = true;                  // U1: warming the chamber, or the bed before leveling
    level = n ? sum / n : 1;
    if (cold) lastAt = now ? now : 1;
    // Bed done, nozzle next: bridge the seconds in between while the print has not begun.
    on = cold || (printing && !begun && lastAt && now - lastAt < 5000);
  }
};

// Finds out which step of a print is going on. No network in here: feed it the "status" part of Moonraker's answer.
struct StepTracker {
  float hot = 0;            // heat left in the bed and nozzles after a print, 1 = hot, 0 = safe to touch
  char tool[16] = "";
  uint32_t toolAt = 0, cancelAt = 0, stepAt = 0;
  bool wasCancelled = false, first = true;
  int shown = -1;

  int update(JsonVariantConst s, PState state, float progress, bool heatersOn, uint32_t now) {
    const char *ps = s["print_stats"]["state"] | "standby", *tl = s["toolhead"]["extruder"] | "";
    bool paused = !strcmp(ps, "paused"), cancelled = !strcmp(ps, "cancelled");
    if (strcmp(tl, tool)) {
      if (tool[0] && !strcmp(ps, "printing") && (float)(s["print_stats"]["filament_used"] | 0.f) > 300) toolAt = now ? now : 1;
      strncpy(tool, tl, sizeof tool - 1);
    }
    if (cancelled && !wasCancelled && !first) cancelAt = now ? now : 1;     // not when the bar starts up after an old cancelled print
    wasCancelled = cancelled; first = false;

    hot = ((float)(s["heater_bed"]["temperature"] | 0.f) - 35) / 65;
    for (const char *e : {"extruder", "extruder1", "extruder2", "extruder3"}) hot = fmaxf(hot, ((float)(s[e]["temperature"] | 0.f) - 45) / 175);
    hot = constrain(hot, 0.f, 1.f);

    int st = stepFromAction(s["machine_state_manager"]["action_code"] | 0);
    if (state == ST_ERROR) st = -1;
    else if (st >= 0) {}
    else if (paused && strstr(s["print_stats"]["exception"]["message"] | "", "runout")) st = ST_RUNOUT;
    else if (toolAt && now - toolAt < 5000 && !strcmp(ps, "printing")) st = ST_TOOL;     // also while the new tool still heats up
    else if (state == ST_PRINTING) {
      int layer = s["print_stats"]["info"]["current_layer"] | 0;
      if (layer == 1) st = ST_FIRST;
      else if (progress >= 0.95f) st = ST_LAST;
    }
    else if (cancelled && state == ST_IDLE && cancelAt && now - cancelAt < 60000) st = ST_CANCEL;
    else if (!heatersOn && hot > 0 && (state == ST_IDLE || state == ST_COMPLETE)) st = ST_COOL;

    // Short gaps between two steps would make the light jump, so a step stays 2 seconds longer.
    if (st >= 0) { shown = st; stepAt = now; }
    else if (state == ST_ERROR || paused || state == ST_COMPLETE || state == ST_HEATING || now - stepAt > 2000) shown = -1;
    return shown;
  }
};
