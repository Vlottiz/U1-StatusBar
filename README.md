# Pulsar

Custom firmware for the BIQU PopStatus LED bar. It shows what your Klipper printer is doing, and its control page is a sibling of [Orbit](https://github.com/Vlottiz/VlottizFillimentHub).

## Install

1. Open your bar's page and find the firmware upload. On popstatus-custom it is on the **Setup** tab. On the original firmware it is under **Settings**, **Firmware Update**.
2. Pick `releases/pulsar-1.4.0.bin`. Keep the bar plugged in until the page comes back.

Wi-Fi, printer and light settings carry over from popstatus-custom. If the bar can't join your Wi-Fi it starts its own network, **Pulsar-Setup**. Join it and the setup page opens, or go to http://192.168.4.1.

## What it shows

- **Printer states:** offline, idle, heating, printing, paused, complete, error.
- **Print steps:** homing, bed leveling, nozzle cleaning, loading and unloading filament, calibrating, tool change, first layer, almost done, out of filament, cancelled, cooling down. Each can be changed or switched off. The first six need a Snapmaker U1, which reports exactly what it is doing. The rest work on any Klipper printer that reports them.
- **Split bar:** while a print warms up, the nozzle fills the left half and the bed the right half, with an animation when both are hot. During a tool change the print moves to the right half and the new nozzle fills the left. Colours and animation can be changed.
- **From G-code:** `M117 light Fireworks` puts an effect on the bar during a print, `M117 light auto` goes back.

## Night mode

A moon button on the page, or set times. At night the bar dims, shows one calm light, or goes dark, and can still show errors, pauses and empty spools. The bar stays off the internet: it takes the time from your printer, and the time zone from your browser the first time you open the page. The button wins until the next set time.

## Backup

Setup → Backup saves every setting to a file and loads it again. Wi-Fi is left out of the file and stays as it is.

## Reconnecting

The bar keeps trying your Wi-Fi after a drop or a power cut. With no printer set it takes the one it finds, if there is exactly one. If that printer comes back on a new address, the bar finds it by its name. If the set port does not answer, it tries 7125 and 80.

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

`sh tests/run.sh` plays a simulated U1 print through the step detection.

## If you can't reach the bar

Use a USB data cable. Your settings are kept.

1. Plug the bar into the computer and open https://espressif.github.io/esptool-js/ in Chrome or Edge.
2. Under **Program**, click **Connect** and pick the bar's port.
3. Set the flash address to `0xC000`, choose `releases/pulsar-1.4.0-usb.bin`, and click **Program**. Don't erase the flash: that deletes your settings.
4. Unplug the bar and plug it back in.

The `-usb` file is only for this. Updating from the browser uses the normal one.

## Credits

Built on [popstatus-custom](https://github.com/ladbeige/popstatus-custom) by ladbeige (MIT). Not made by or connected to BIQU / BigTreeTech. Some effects flash fast and can bother people who are sensitive to flashing lights.
