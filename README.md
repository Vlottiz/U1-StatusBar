# Pulsar

Custom firmware for the BIQU PopStatus LED bar. It shows what your Klipper printer is doing, and its control page is a sibling of [Orbit](https://github.com/Vlottiz/VlottizFillimentHub).

## Install

1. Open your bar's page and find the firmware upload. On popstatus-custom it is on the **Setup** tab. On the original firmware it is under **Settings**, **Firmware Update**.
2. Pick `releases/pulsar-1.0.1.bin`. Keep the bar plugged in until the page comes back.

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

## If you can't reach the bar

Use a USB data cable. Your settings are kept.

1. Plug the bar into the computer and open https://espressif.github.io/esptool-js/ in Chrome or Edge.
2. Under **Program**, click **Connect** and pick the bar's port.
3. Set the flash address to `0xC000`, choose `releases/pulsar-1.0.1-usb.bin`, and click **Program**. Don't erase the flash: that deletes your settings.
4. Unplug the bar and plug it back in.

The `-usb` file is only for this. Updating from the browser uses the normal one.

## Credits

Built on [popstatus-custom](https://github.com/ladbeige/popstatus-custom) by ladbeige (MIT). Not made by or connected to BIQU / BigTreeTech. Some effects flash fast and can bother people who are sensitive to flashing lights.
