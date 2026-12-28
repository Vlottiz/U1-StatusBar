"""Packs web/ into src/web_assets.h (gzip) and writes build/demo.html, a copy of the page that runs without a bar.
PlatformIO runs this before every build. By hand: python tools/embed.py"""
import base64, gzip, json, pathlib, re

try:
    Import("env")  # noqa: F821  (PlatformIO)
    root = pathlib.Path(env["PROJECT_DIR"])  # noqa: F821
except NameError:
    root = pathlib.Path(__file__).resolve().parent.parent
web = root / "web"
read = lambda n: (web / n).read_text(encoding="utf-8")

page = re.sub(r"/\*\{\{([\w.]+)\}\}\*/", lambda m: read(m[1]), read("index.html"))

out = ["#pragma once", "// Made by tools/embed.py from web/. Do not edit.", "#include <Arduino.h>", ""]
for name, data in [("INDEX", page.encode()), ("FX_WASM", (web / "fx.wasm").read_bytes()), ("MANIFEST", read("manifest.json").encode()), ("ICON", read("icon.svg").encode())]:
    z = gzip.compress(data, 9, mtime=0)
    out.append(f"static const uint8_t {name}_GZ[] PROGMEM = {{{','.join(map(str, z))}}};")
target, text = root / "src" / "web_assets.h", "\n".join(out) + "\n"
if not target.exists() or target.read_text() != text:
    target.write_text(text)

rows = re.findall(r'^  \{"(.+?)", "(.+?)", 0x(\w{6}), 0x(\w{6}), (\d), (\d), (\d)\}', (root / "src/fx_list.h").read_text(), re.M)
meta = {"effects": [[a, b, c, d, int(e), int(f), int(g)] for a, b, c, d, e, f, g in rows], "states": re.findall(r'"(.+?)"', re.search(r"STATE_NAMES\[ST_COUNT\] = \{(.*?)\};", (root / "src/config.cpp").read_text(), re.S)[1])}
mock = read("mock.js").replace("{{WASM}}", base64.b64encode((web / "fx.wasm").read_bytes()).decode()).replace("{{META}}", json.dumps(meta))
icon = "data:image/svg+xml;base64," + base64.b64encode(read("icon.svg").encode()).decode()
demo = page.replace('<link rel="manifest" href="/manifest.json">', "").replace("/icon.svg", icon).replace("<body>", "<body><script>" + mock + "</script>", 1)
(root / "build").mkdir(exist_ok=True)
(root / "build/demo.html").write_text(demo, encoding="utf-8")
