#pragma once
#include <time.h>
#include <sys/time.h>
#include "config.h"

// The bar has no clock of its own and never goes on the internet. It takes the time from the printer, which puts it in every
// answer, or from the browser when the page is open. The time zone comes from the browser once and is kept.

// "Mon, 28 Dec 2026 02:54:10 GMT" -> seconds since 1970, 0 = not a date
static uint32_t httpDate(const char *s) {
  int d, y, h, mi, se; char mon[4];
  if (!s || sscanf(s, "%*3s, %d %3s %d %d:%d:%d", &d, mon, &y, &h, &mi, &se) != 6) return 0;
  const char *all = "JanFebMarAprMayJunJulAugSepOctNovDec", *p = strstr(all, mon);
  if (!p || y < 2025 || y > 2100) return 0;                       // a printer that lost its own clock says 1970 or 2000
  int m = (p - all) / 3 + 1, yy = m <= 2 ? y - 1 : y, mm = m <= 2 ? m + 9 : m - 3;
  int32_t days = 365 * yy + yy / 4 - yy / 100 + yy / 400 + (153 * mm + 2) / 5 + d - 1 - 719468;
  return (uint32_t)days * 86400u + h * 3600 + mi * 60 + se;
}

static uint8_t clockFrom = 0;       // 0 not set, 1 printer, 2 browser (wins)
static void clockSet(uint32_t t, uint8_t from) {
  if (t < 1735689600u || from < clockFrom) return;
  if (from == clockFrom && labs((long)(time(nullptr) - (time_t)t)) < 3) return;
  timeval v = {}; v.tv_sec = t; settimeofday(&v, nullptr); clockFrom = from;
}
static void clockZone() { setenv("TZ", cfg.tz.length() ? cfg.tz.c_str() : "UTC0", 1); tzset(); }

// minutes since midnight, -1 = not known yet
static int clockMinute() {
  if (!clockFrom || !cfg.tz.length()) return -1;
  time_t t = time(nullptr); struct tm l; localtime_r(&t, &l);
  return l.tm_hour * 60 + l.tm_min;
}

static bool inNight(int m, int from, int to) { return from <= to ? m >= from && m < to : m >= from || m < to; }

// The schedule only acts at the moment it changes, so the switch on the page wins until the next set time. What it last did is
// saved, so after a power cut in the night the bar is still in night mode before it knows the time. true = save the settings.
static bool nightTick(NightCfg &n, int minute) {
  if (!n.autoOn || minute < 0) return false;
  bool s = inNight(minute, n.from, n.to);
  if (s == n.sched) return false;
  n.sched = n.on = s;
  return true;
}
