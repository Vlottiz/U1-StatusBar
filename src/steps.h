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

// Is the printer waiting for heat, and what should the split bar show? Goes by the temperatures, not by the position in the
// file: Orca puts pictures at the top of a file, so a print can be a few percent in before the first heater is switched on.
struct HeatWatch {
  bool on = false, anyOn = false;
  float level = 1;          // everything together, 0..1
  float nozzle = 0, bed = 0;// the two gauges, 0..1
  int scene = 0;            // 0 nothing, 1 a print is warming up, 2 a nozzle warms up in the middle of a print
  uint32_t readyN = 0;      // goes up by one each time bed and nozzle have reached printing temperature
  bool begun = false;       // the print itself has started
  bool ready = false, warmed = false;
  float want = 0;           // nozzle temperature of the first layer according to the file, 0 = not known
  uint32_t near_[5] = {};
  bool low[5] = {};
  char tool[16] = "";
  uint32_t toolAt = 0, hotAt = 0;

  // pre: also when the next nozzle warms up in the background
  void update(JsonVariantConst s, uint32_t now, bool pre = true) {
    static const char *H[] = {"heater_bed", "extruder", "extruder1", "extruder2", "extruder3"};
    if (!now) now = 1;
    const char *ps = s["print_stats"]["state"] | "standby", *tl = s["toolhead"]["extruder"] | "extruder";
    bool printing = !strcmp(ps, "printing");
    if (!printing && strcmp(ps, "paused")) { begun = ready = warmed = false; toolAt = hotAt = 0; }
    if (strcmp(tl, tool)) { if (tool[0] && printing && (begun || ready)) toolAt = now; strncpy(tool, tl, sizeof tool - 1); }

    // A start G-code can heat to full temperature just to purge, then cool down to clean and probe, and only then heat up for
    // real (the U1 does). So if the file counts its layers, everything before layer 1 is still getting ready.
    int layer = s["print_stats"]["info"]["current_layer"] | 0; float used = s["print_stats"]["filament_used"] | 0.f;
    bool prep = (int)(s["print_stats"]["info"]["total_layer"] | 0) > 0 && layer < 1 && used < 3000;    // 3 m: a file that gives a total but never counts

    float tgt[5], frac[5], sum = 0; int n = 0, act = 1; anyOn = false;
    for (int i = 0; i < 5; i++) {
      float tmp = s[H[i]]["temperature"] | 0.f; tgt[i] = s[H[i]]["target"] | 0.f;
      if (!strcmp(H[i], tl)) act = i;
      if (tgt[i] < 1) { low[i] = false; frac[i] = 0; near_[i] = 0; continue; }
      anyOn = true;
      // There at 1 degree below, or after 8 seconds within 3 (Klipper itself goes on at 2). Once there, only a drop of 6 counts,
      // or it would flicker around the target.
      if (tmp < tgt[i] - 3) near_[i] = 0; else if (!near_[i]) near_[i] = now;
      if (low[i] || (!begun && !near_[i])) low[i] = !(tmp >= tgt[i] - 1 || (near_[i] && now - near_[i] > 8000));
      else low[i] = tmp < tgt[i] - 6;
      // One fixed scale: empty at room temperature (25), full at the target. Halfway means halfway.
      // Until the print begins the nozzle is measured against what the print will need, also while it is held lower to clean or probe.
      float goal = i && !begun && want > tgt[i] ? want : tgt[i];
      frac[i] = !low[i] && goal <= tgt[i] ? 1.f : constrain((tmp - 25) / fmaxf(goal - 25, 1), 0.f, 0.99f);
      sum += constrain(tmp / tgt[i], 0.f, 1.f); n++;
    }
    level = n ? sum / n : 1; bed = frac[0];
    if (!printing) { scene = 0; on = low[0] || low[1] || low[2] || low[3] || low[4]; return; }

    // before the print: the nozzle in use, or the hottest one if that is still off
    int noz = act;
    if (tgt[act] < 1) for (int i = 1; i < 5; i++) if (tgt[i] > tgt[noz]) noz = i;
    if (!low[0] && !low[act] && !prep && (layer >= 1 || used > 300)) begun = true;

    int a = s["machine_state_manager"]["action_code"] | 0;
    bool room = a == 3 || a == 257;                                                            // U1: warming the chamber, or the bed before leveling
    // Below 170 is not a printing temperature: many printers stop at 140 to 160 to probe the bed.
    bool hot = tgt[noz] >= 170 && !low[noz] && !low[0] && !room && !prep;
    if (!hot) hotAt = 0; else if (!hotAt) hotAt = now;
    if (ready && !begun && (low[0] || prep || (tgt[noz] >= 1 && tgt[noz] < 170))) ready = false;
    if (!ready && (begun || (hot && (tgt[0] > 0 || now - hotAt > 3000)))) { ready = true; if (warmed) readyN++; warmed = false; }

    if (!ready) { scene = 1; warmed = true; on = true; nozzle = frac[noz]; return; }
    on = low[act];
    int show = 0;
    if (low[act] || (toolAt && now - toolAt < 4000)) show = act;                               // at least 4 seconds, also if it was hot already
    else if (pre && begun) for (int i = 1; i < 5; i++) if (i != act && low[i] && tgt[i] >= 170) show = i;
    scene = show ? 2 : 0;
    if (show) nozzle = frac[show];
    if (show == act) level = frac[act];
  }
};

// Finds out which step of a print is going on. No network in here: feed it the "status" part of Moonraker's answer.
struct StepTracker {
  static constexpr float COOL_BED = 45, COOL_NOZZLE = 60;   // below both of these a print has cooled down
  float hot = 0;            // heat left in the bed and nozzles after a print, 1 = hot, 0 = cooled down
  bool cooled = false;      // stays set until a heater goes on, so a reading that wobbles around the limit does not bring the light back
  char tool[16] = "";
  uint32_t toolAt = 0, cancelAt = 0, stepAt = 0;
  bool wasCancelled = false, first = true;
  int shown = -1;

  int update(JsonVariantConst s, PState state, float progress, bool heatersOn, uint32_t now, bool noTool = false) {
    const char *ps = s["print_stats"]["state"] | "standby", *tl = s["toolhead"]["extruder"] | "";
    bool paused = !strcmp(ps, "paused"), cancelled = !strcmp(ps, "cancelled");
    if (strcmp(tl, tool)) {
      if (tool[0] && !strcmp(ps, "printing") && (float)(s["print_stats"]["filament_used"] | 0.f) > 300) toolAt = now ? now : 1;
      strncpy(tool, tl, sizeof tool - 1);
    }
    if (cancelled && !wasCancelled && !first) cancelAt = now ? now : 1;     // not when the bar starts up after an old cancelled print
    wasCancelled = cancelled; first = false;

    hot = ((float)(s["heater_bed"]["temperature"] | 0.f) - COOL_BED) / 55;
    for (const char *e : {"extruder", "extruder1", "extruder2", "extruder3"}) hot = fmaxf(hot, ((float)(s[e]["temperature"] | 0.f) - COOL_NOZZLE) / 160);
    hot = constrain(hot, 0.f, 1.f);
    if (heatersOn) cooled = false; else if (hot <= 0) cooled = true;

    int st = stepFromAction(s["machine_state_manager"]["action_code"] | 0);
    if (state == ST_ERROR) st = -1;
    else if (st >= 0) {}
    else if (paused && strstr(s["print_stats"]["exception"]["message"] | "", "runout")) st = ST_RUNOUT;
    else if (!noTool && toolAt && now - toolAt < 5000 && !strcmp(ps, "printing")) st = ST_TOOL;     // also while the new tool still heats up
    else if (state == ST_PRINTING) {
      int layer = s["print_stats"]["info"]["current_layer"] | 0;
      if (layer == 1) st = ST_FIRST;
    }
    else if (cancelled && state == ST_IDLE && cancelAt && now - cancelAt < 60000) st = ST_CANCEL;
    else if (!heatersOn && !cooled && (state == ST_IDLE || state == ST_COMPLETE)) st = ST_COOL;

    // Short gaps between two steps would make the light jump, so a step stays 2 seconds longer.
    if (st >= 0) { shown = st; stepAt = now; }
    else if (state == ST_ERROR || paused || state == ST_COMPLETE || state == ST_HEATING || now - stepAt > 2000) shown = -1;
    return shown;
  }
};

// After a print: "complete" for the time you set, then the cooling light, and once cooled down "complete" again until the
// print is cleared on the printer or the next one starts. Without a cooling light it goes to idle.
struct AfterPrint {
  bool cooling = false;
  PState update(PState state, bool held, bool coolStep) {     // held: the time for "complete" is over
    if (state != ST_COMPLETE) { cooling = false; return state; }
    if (!held) return ST_COMPLETE;
    if (coolStep) { cooling = true; return ST_COOL; }
    return cooling ? ST_COMPLETE : ST_IDLE;
  }
};
