#pragma once
// Stand-in for the ESP32 HTTPClient: real requests, through curl.
#include <string>
#include <stdio.h>
struct HTTPClient {
  std::string url, body, date; int ct = 1000, rt = 1000;
  void setConnectTimeout(int m) { ct = m; } void setTimeout(int m) { rt = m; }
  bool begin(const String &u) { url = u.c_str(); return true; }
  int GET() {
    std::string c = "curl -s --noproxy '*' --connect-timeout " + std::to_string(ct / 1000.0) + " -m " + std::to_string(rt / 1000.0) + " -w '\n%header{date}\n%{http_code}' '" + url + "'";
    FILE *f = popen(c.c_str(), "r"); char b[512]; size_t n; std::string o; while ((n = fread(b, 1, sizeof b, f)) > 0) o.append(b, n); pclose(f);
    size_t p = o.rfind('\n'); int code = atoi(o.c_str() + p + 1); { size_t q = o.rfind('\n', p - 1); date = o.substr(q + 1, p - q - 1); body = o.substr(0, q); } return code ? code : -1;
  }
  String getString() { return String(body.c_str()); }
  void collectHeaders(const char **, int) {}
  String header(const char *) { return String(date.c_str()); }
  void end() {}
};
