#pragma once
#include "config.h"

struct FxInputs {
  float progress = 0;    // print progress 0..1
  float heat = 0;        // heat-up progress 0..1 (1 = at temperature)
  bool heating = false;  // printer is currently heating
  float nozzle = 0, bed = 0;   // the two gauges of the split bar, 0..1
  float sound = 0;       // mic level 0..1
  uint8_t live = 0;      // what the printer is doing, for effects that follow a print: 0 nothing, 1 heating, 2 printing, 3 done
  bool soundMod = false; // brightness follows sound
  float bass = 0, mid = 0, high = 0; // drums / instruments / cymbals, 0..1 (microphone or a song sent from the music page)
};

void fxBegin();
// Pick what to show. A change starts a short transition (the lightsaber retracts).
void fxSetLook(const Look &look, uint8_t nowLive = 0);
// Three in one: the bar is split in three and each third runs its own look.
void fxSetTriple(const Look *looks);
// The split bar, drawn on top of the look that was set.
enum SplitScene : uint8_t { SP_NONE = 0, SP_START, SP_TOOL, SP_READY };
#define READY_S 2.8f           // length of the "both at temperature" animation
void fxSplit(uint8_t scene);
// Night brightness 0..1, below 0 = normal. Fades over about two seconds; now = at once.
void fxNight(float bright, bool now = false);
// A made-up warm-up and tool change to show it without printing. t in seconds; false = over.
bool fxSplitDemo(float t, uint8_t &scene, float &nozzle, float &bed);
// Render one frame and push it to the strip.
void fxFrame(const FxInputs &in);
// Copy of what the bar is showing right now (for the live view on the settings page): n * 3 bytes RGB, returns n.
int fxLastFrame(uint8_t *dst);
