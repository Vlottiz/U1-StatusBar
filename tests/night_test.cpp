// Night mode through a few days.  Run: sh tests/run.sh
#include <string.h>
#include <stdio.h>
#include "steps.h"
uint32_t g_now = 0;
#include "night.h"
Config cfg;
static int bad = 0;
static void is(const char *w, long a, long b) { bool ok = a == b; bad += !ok; printf("%s night: %-52s %ld\n", ok ? "ok  " : "FAIL", w, a); }
int main() {
  is("printer date", httpDate("Mon, 28 Dec 2026 02:54:10 GMT"), 1798426450);
  is("leap day", httpDate("Tue, 29 Feb 2028 23:59:59 GMT"), 1835481599);
  is("printer without a clock", httpDate("Thu, 01 Jan 1970 00:10:00 GMT"), 0);
  is("nonsense", httpDate("hello"), 0);
  NightCfg n; n.autoOn = true; n.from = 1320; n.to = 420;
  is("noon: nothing changes", nightTick(n, 720), 0); is("off", n.on, 0);
  is("22:00 on", nightTick(n, 1320) && n.on, 1); is("saved once only", nightTick(n, 1321), 0);
  n.on = false; nightTick(n, 1400); is("switched off by hand at 23:20: stays off", n.on, 0);
  nightTick(n, 420); is("07:00 off", n.on, 0);
  n.on = true; nightTick(n, 800); is("switched on by hand in the day: stays on", n.on, 1);
  nightTick(n, 1320); is("22:00 on", n.on, 1); nightTick(n, 419); is("06:59 on", n.on, 1); nightTick(n, 420); is("07:00 off again", n.on, 0);
  nightTick(n, 1320); is("power cut at night, no time yet: stays on", !nightTick(n, -1) && n.on, 1); nightTick(n, 600); is("power back at 10:00: off", n.on, 0);
  is("same start and end = never", inNight(300, 300, 300), 0); is("daytime range", inNight(600, 540, 1020) && !inNight(1020, 540, 1020), 1);
  n.autoOn = false; n.on = true; nightTick(n, 720); is("no schedule: only the switch", n.on, 1);
  printf(bad ? "%d FAILED\n" : "all good\n", bad); return bad;
}
