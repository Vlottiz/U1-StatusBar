// Does the bar find the port that works?  Run: sh tests/run.sh  (ports_server.py plays the printers)
#include <string>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct String : std::string { String() {} String(const char *c) : std::string(c ? c : "") {} String(const std::string &s) : std::string(s) {} explicit String(int v) : std::string(std::to_string(v)) {} };
#include "moonraker.h"
static int bad = 0;
static void is(const char *what, long got, long want) { bool ok = got == want; bad += !ok; printf("%s %-58s %ld\n", ok ? "ok  " : "FAIL", what, got); }
int main() {
  is("7125 set, 7125 open", mkFindPort("127.0.0.2", 7125, 500), 7125);
  is("wrong port set, 7125 open", mkFindPort("127.0.0.2", 9999, 500), 7125);
  is("80 set, page there is not Moonraker, 7125 open", mkFindPort("127.0.0.2", 80, 500), 7125);
  is("7125 set but closed, 80 passes it on", mkFindPort("127.0.0.3", 7125, 500), 80);
  is("own port 7130 set and working: stays", mkFindPort("127.0.0.4", 7130, 500), 7130);
  is("only a normal web page: none", mkFindPort("127.0.0.5", 7125, 500), 0);
  is("nothing there: none", mkFindPort("127.0.0.9", 7125, 500), 0);
  is("Klipper still starting: found, no name", mkIs("127.0.0.6", 7125, 500) && mkName("127.0.0.6", 7125).empty(), 1);
  is("name", mkName("127.0.0.2", 7125) == "U1", 1);
  JsonDocument d; is("web page instead of JSON", mkGet("127.0.0.5", 80, "/server/info", d, 500, 500), -100);
  JsonDocument e; is("closed port", mkGet("127.0.0.9", 7125, "/server/info", e, 500, 500), -1);
  printf(bad ? "%d FAILED\n" : "all good\n", bad); return bad;
}
