#pragma once
#include <Arduino.h>

// ---- Hardware (read out of the stock v1.0.0 firmware) ----
#define PIN_LED        5
#define MAX_LEDS       60
#define DEFAULT_LEDS   27
#define PIN_I2C_SDA    2
#define PIN_I2C_SCL    3
#define PIN_I2S_MCLK   0
#define PIN_I2S_BCK    1
#define PIN_I2S_WS     4
#define PIN_I2S_DOUT   7
#define PIN_I2S_DIN    10

#define FW_NAME        "Pulsar"
#define FW_VERSION     "1.4.2"

// ---- Effects ----
enum EffectId : uint8_t {
  FX_OFF = 0, FX_SOLID, FX_BREATHE, FX_FLASH, FX_FLOW, FX_MARQUEE, FX_CYCLE, FX_RAINBOW,
  FX_PROGRESS, FX_SOUND,
  FX_KNIGHT, FX_CYLON, FX_FLUX, FX_SABER, FX_WARP, FX_TRACTOR, FX_HAL, FX_TRON, FX_MATRIX,
  FX_REDALERT, FX_ARC, FX_HYPER, FX_PORTAL, FX_TELEPORT, FX_PROTON,
  FX_AMBULANCE, FX_POLICE, FX_FIRETRUCK, FX_HAZARD, FX_TURN, FX_BEACON, FX_LIGHTHOUSE, FX_CANDLE,
  FX_CAMPFIRE, FX_LAVA, FX_AURORA, FX_OCEAN, FX_STORM, FX_RAIN, FX_SNOW, FX_SUNRISE, FX_HEARTBEAT,
  FX_XMAS, FX_HALLOWEEN, FX_FIREWORKS, FX_DISCO, FX_STROBE, FX_TWINKLE, FX_COMET, FX_BOUNCE,
  FX_PACMAN, FX_NEON, FX_SONAR, FX_PLASMA, FX_METEOR, FX_BAND,
  FX_VOICE, FX_GHOST, FX_DESTRUCT, FX_FIVETONE, FX_POLICEBOX, FX_RACE, FX_STAR, FX_SHIELD, FX_INVADERS, FX_BOSS,
  FX_ORBIT, FX_PULSAR, FX_HEATUP, FX_LAYERS,
  FX_HOMING, FX_PROBE, FX_WIPE, FX_FEED, FX_PULL, FX_SWAP,
  FX_COUNT
};

// ---- Printer states ----
enum PState : uint8_t {
  ST_OFFLINE = 0, ST_IDLE, ST_HEATING, ST_PRINTING, ST_PAUSED, ST_COMPLETE, ST_ERROR,
  // steps: shown on top of the states above while they last, each can be switched off (cfg.steps)
  ST_HOMING, ST_LEVEL, ST_CLEAN, ST_LOAD, ST_UNLOAD, ST_CALIB, ST_TOOL, ST_FIRST, ST_UNUSED /* was "almost done"; keeps its place, saved settings go by number */, ST_RUNOUT, ST_CANCEL, ST_COOL,
  ST_COUNT
};

struct Look {
  uint8_t effect;
  uint32_t c1;
  uint32_t c2;
  uint8_t speed;      // 1..100
  uint8_t bright;     // 1..100 (relative to master)
  bool react = false; // brightness follows sound from the microphone
  uint8_t band = 0;   // three-in-one only: this third follows 1 = bass (drums), 2 = mids (instruments), 3 = highs (cymbals)
};

// The bar split in two while something heats up
enum ReadyAnim : uint8_t { RA_MEET = 0, RA_BLINK, RA_SWEEP, RA_SPARKLE, RA_RIPPLE, RA_NONE, RA_COUNT };
struct SplitCfg {
  bool start = true;            // start of a print: nozzle left, bed right
  bool tool = true;             // tool change: nozzle left, the printing light right
  bool pre = true;              // already split while the next nozzle warms up in the background
  uint32_t nozzle = 0xFF7020, bed = 0x40A0FF, ready = 0x50FF90;
  bool centre = false;          // gauges fill from the middle of their half to both sides instead of left to right
  uint8_t anim = RA_MEET;       // what happens when both are at temperature
};

enum NightMode : uint8_t { NM_DIM = 0, NM_GLOW, NM_OFF };
struct NightCfg {
  bool on = false;              // night mode is on right now
  bool autoOn = false;          // follow the clock
  bool sched = false;           // what the clock said last (see night.h)
  uint16_t from = 22 * 60, to = 7 * 60;   // minutes since midnight
  uint8_t mode = NM_DIM, bright = 15;
  uint32_t glow = 0xFF6A20;     // colour of the night light
  bool alert = true;            // errors, pauses and empty spools still show (dimmed) in glow and off
};

struct Config {
  // lights
  bool on = true;
  uint8_t master = 60;          // 1..100
  bool reverse = true;
  uint8_t leds = DEFAULT_LEDS;
  uint8_t lit = 0;              // only light the first N LEDs, the rest stay off (0 = all of them)
  uint8_t order = 0;            // 0=GRB 1=RGB 2=BRG 3=RBG 4=GBR 5=BGR
  uint16_t powerLimitMa = 550;  // keeps total draw near the stock 3 W
  bool manual = false;          // true = always show `manualLook`
  Look manualLook;
  Look states[ST_COUNT];
  uint32_t steps = ~(1u << ST_UNUSED);  // bit per state: which steps may take over the light
  SplitCfg split;
  NightCfg night;
  String tz;                    // time zone rule, from the browser
  bool triple = false;          // "three in one": the bar is split in three and each third shows its own look (only while Always on)
  Look tripleLooks[3];
  uint16_t completeHoldS = 120; // show "complete" this long, then idle
  uint16_t offAfterMin = 0;     // follow-printer mode: turn the light off this many minutes after a print finishes (0 = never)
  uint8_t micGain = 50;         // 1..100 microphone sensitivity
  // network
  String ssid, pass;
  String host = "pulsar";
  String printerHost;
  uint16_t printerPort = 7125;
  String printerName;           // the printer's own name, to find it again when its address changes
};

extern Config cfg;

void configDefaults();
bool configReset();   // light settings back to the defaults, keeps Wi-Fi, device name and printer; false = could not save
bool configLoad();
bool configSave();   // false = not saved
String configToJson();
bool configFromJson(const String &json);

// Local-only guard: the firmware may only connect to private network addresses (10.x, 172.16-31.x, 192.168.x, 169.254.x).
// Anything else, including website names and public IPs, is refused.
bool isPrivateIp(const String &s);

const char *effectName(uint8_t id);
bool effectEnabled(uint8_t id);
uint32_t effectColor(uint8_t id, int which);   // a good starting colour 1 / 2 for each effect
const char *stateName(uint8_t id);
