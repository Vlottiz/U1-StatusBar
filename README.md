# Pulsar

Custom firmware for the BIQU PopStatus LED bar. It shows what your Klipper printer is doing, and its control page is a sibling of [Orbit](https://github.com/Vlottiz/VlottizFillimentHub).

## Install

1. Open your bar's page and find the firmware upload. On popstatus-custom it is on the **Setup** tab. On the original firmware it is under **Settings**, **Firmware Update**.
2. Pick `releases/pulsar-1.0.0.bin`. Keep the bar plugged in until the page comes back.

Wi-Fi, printer and light settings carry over from popstatus-custom. If the bar can't join your Wi-Fi it starts its own network, **Pulsar-Setup**. Join it and the setup page opens, or go to http://192.168.4.1.

## Build it yourself

    pio run

The result is `.pio/build/pulsar/firmware.bin`.

| | |
|---|---|
| `src/fx_list.h` | Every effect: name, group, colours, and whether it is in the menus |
| `src/effects.cpp` | How each effect is drawn |
| `src/main.cpp` | Wi-Fi, printer, microphone and web server |
| `web/` | The control page. `tools/embed.py` packs it into the firmware on every build |
| `web/fx.wasm` | The effect code built for the browser. Run `tools/build_wasm.sh` after changing `effects.cpp` |

Every build also writes `build/demo.html`, the control page with a pretend printer. Open it in a browser to work on the look without a bar.

## If it won't start

With a USB data cable, where COMPORT is the port the bar shows up as:

    python -m pip install esptool
    esptool --chip esp32c3 --port COMPORT erase-region 0xc000 0x2000
    esptool --chip esp32c3 --port COMPORT write-flash 0x10000 releases/pulsar-1.0.0.bin

## Credits

Built on [popstatus-custom](https://github.com/ladbeige/popstatus-custom) by ladbeige (MIT). Not made by or connected to BIQU / BigTreeTech. Some effects flash fast and can bother people who are sensitive to flashing lights.
