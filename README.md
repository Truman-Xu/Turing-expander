# Turing Expander

A Volts-style expander for the Music Thing Modular **Workshop System Computer**
Turing Machine card, using an **Intech Studio Grid PO16** as the expander, plugged
straight into the Computer's USB port.

Based on Tom Whitwell's Turing Machine card v1.5
([upstream source](https://github.com/TomWhitwell/Workshop_Computer/tree/main/releases/03_Turing_Machine),
commit `4fc4a95`). See [docs/](docs/) for the original card's manual and technical notes.

## What it does

| Z switch | Behaviour |
| --- | --- |
| **Up** | Stock Turing Machine. Grid LEDs off, pots ignored. |
| **Middle** (preset 2) | **Volts mode**: each Grid pot sets the voltage for one bit of the shift register. Each output is the sum of the pots in the loop whose bits are on (clipped at full scale). The Grid shows the loop and the pot positions (see below). |

- **Top 8 pots** (rows 1–2) → channel 1, bits 0–7.
- **Bottom 8 pots** (rows 3–4) → channel 2, bits 0–7.
- **Loop length 16**: all 16 pots follow one register and both channels output the same values.
- **Grid LEDs**: pots inside the loop glow dim white (fixed 10 % brightness). Active bits are red, 25–100 % brightness following the pot position, as they shift across. With loop lengths below 8, the unused pots in each section are dark and never become active.
- Pitch CV outs fit the summed voltage to the preset's scale; CV/Audio outs give it unquantised.
- One pot fully up with its bit on gives (almost) full scale, so a single active bit in a locked loop turns the Grid into a step sequencer.
- **X knob** loop lengths: 2, 3, 4, 5, 6, 8, 16.
- The Main knob still controls randomness, so you can lock, slip or randomise the pattern as usual.

### BU16 buttons (preset 2)

Inspired by the Moog Labyrinth sequencer. Row 1 edits channel 1, row 2 edits channel 2; at loop length 16 both rows edit the chained sequence. Row 3 holds latching Mute and Reverse. The bottom-right button is **Shift**.

| | Column 1 | Column 2 | Column 3 | Column 4 |
| --- | --- | --- | --- | --- |
| **Row 1–2 press** | Bit on | Bit off | Shift pattern left | Shift pattern right |
| **Row 1–2 Shift +** | Save pattern | Recall pattern | Reset to start position | Clear all bits |
| **Row 3 press** (latching) | Mute ch 1 (red) | Mute ch 2 (red) | Reverse ch 1 (orange) | Reverse ch 2 (orange) |
| **Row 4 Shift +** | Previous Grid page | Next Grid page | | (Shift) |

- **Bit on / off** act on clock steps, like a write head: while the key is held, each bit that steps into the first position (the top-left pot of that channel) is turned on (or off). A tap that starts and ends between two steps does nothing.
- **Shift left / right** rotates the loop by one step, wrapping within the loop length.
- **Save** stores the bit pattern as it was at the start position. **Recall** loads it and makes the current step the start position. Patterns are saved per channel (plus one for the chained 16-step loop) and kept in flash, written about 2 s after the last save.
- **Reset to start position** rotates the loop back to where it started without changing the bits. **Clear** turns all bits off.
- Edits mirror the loop through all 8 (or 16) pots, so the LEDs show the locked loop straight away. Changing the loop length makes the current step the new start position.
- **Mute** silences the channel at once: pulses off, CV/Audio out at 0 V, pitch CV at 0 V plus the CV 2 offset (if patched). The sequence keeps running; unmuting resumes on the next clock step.
- **Reverse** steps the loop the other way (bits move right to left across the pots). Random flips work as usual.
- **Page keys** (Shift + row 4, buttons 1–2) change pages on every module. They need the BU16 script on each page, and the PO16 script only lives on page 1, so other pages are free for other uses.
- Buttons and their LEDs only act with Z in the middle, like the pots. Mute and Reverse stay latched if you switch away and back.

## Hardware

- Workshop System Computer **Rev 1.1** (January 2025 or later). Earlier boards can't detect USB host mode.
- Intech Studio Grid **PO16**, firmware **v1.5.8 or later**, optionally chained to a **BU16** for the buttons (with its own script).
- A **powered USB hub** between the Computer and the Grid. The Computer's port only supplies about 150 mA.

The Computer chooses its USB role at **power-up**:
- Grid or hub plugged in → USB host, Grid mode.
- Laptop plugged in → normal USB-MIDI device; the [Turing Machine web editor](https://tomwhitwell.github.io/Turing_Machine_Workshop_Computer/) works as usual.

Power-cycle the Workshop System after changing what's plugged in.

## Setup

### 1. Grid

1. Update the modules to firmware v1.5.8 or later in Grid Editor.
2. Select the PO16 → **Element 16 (System)** → **Setup** event (not Utility).
3. Add a Code block, paste [grid/po16_paste.lua](grid/po16_paste.lua), and click **Store**.
4. Do the same on the BU16 with [grid/bu16_paste.lua](grid/bu16_paste.lua). For the page keys to work from other pages, paste it into the BU16's Setup on those pages too.

[grid/po16_turing_volts.lua](grid/po16_turing_volts.lua) and [grid/bu16_buttons.lua](grid/bu16_buttons.lua) are the same scripts with comments.

### 2. Build the firmware

Needs the Pico SDK **2.2.0** (TinyUSB **0.20.0**), the Arm GNU toolchain (tested with 14.2), CMake and Ninja.

```bash
git clone --depth 1 --branch 2.2.0 https://github.com/raspberrypi/pico-sdk.git
```

```bash
cd pico-sdk && git submodule update --init --depth 1 lib/tinyusb && cd lib/tinyusb && git fetch --depth 1 origin tag 0.20.0 && git checkout 0.20.0 && cd ../../..
```

```bash
source env.sh && cmake -S firmware -B firmware/build -G Ninja -DCMAKE_BUILD_TYPE=Release && ninja -C firmware/build
```

`env.sh` picks up `PICO_SDK_PATH` and `PICO_TOOLCHAIN_PATH` if they're set. Otherwise it looks for `pico-sdk/` and `toolchain/arm-gnu-toolchain-*/` in this folder or the one above.

### 3. Flash

Connect the Computer to your laptop, pull off the main knob, hold the button behind it, and tap **Reset/Load**. Then:

```bash
./flash.sh
```

## Protocol

Grid script ↔ firmware, all on USB MIDI cable 0:

| Direction | Message | Meaning |
| --- | --- | --- |
| Grid → Computer | ch 1, CC 32+v, 0–127 | Pot v moved (v = 0–15, row-major from the top-left) |
| Grid → Computer | ch 1, Note 32+b, velocity >0 / 0 | BU16 button b pressed / released |
| Computer → Grid | ch 16, CC 64+b, 0 / 1 / 2 | BU16 button b's LED off / red / orange (buttons 8–11) |
| Grid → Computer | ch 16, CC 125 | A module's Setup ran (boot or page change): the Computer re-sends LEDs, re-requests pot values and drops held keys |
| Computer → Grid | ch 16, CC v, 0 / 1 / 127 | Pot v is outside the loop (dark) / in the loop (dim white) / active (red) |
| Computer → Grid | ch 16, CC 127 | Grid re-sends every pot value (sent at 0.3 s, 1 s and 2.5 s after the Grid is detected) |

[grid/test_grid.py](grid/test_grid.py) stands in for the Computer, so you can test the Grid side from a laptop (`pip install mido python-rtmidi`):

```bash
python3 grid/test_grid.py dump
```

Other commands: `chase`, `led N`, `off`, `loop LEN [ACTIVE...]` (for example `loop 5 0 3 9`).

### Grid notes

- `rx_mode(0, 3)` is required. The mask bits are 1 = forward from USB, 2 = handle external (host) MIDI in Lua, 4 = handle internal. With only bit 1 set, `midirx_cb` never fires.
- Each pot's own Color block runs on every turn and would repaint the LED. The script replaces each pot's `led_color`/`led_value` methods with no-ops (again on every dump request) and paints layer 1 itself with the global `led_color`/`led_value` functions, which aren't affected.
- The script repaints a pot when it turns by hooking `midi_auto_p1`, which each pot's MIDI block calls on every turn.
- On Grid firmware 1.5.8, `page_next()` does nothing and `page_prev()` doesn't exist; the BU16 script uses `page_load()`.
- The paste script must stay under Grid Editor's 908-character limit for one code block.
- Grid Editor's debug panel has a Lua **Evaluate** console, handy for checking module state.

## Firmware changes vs. upstream v1.5

- `GridLink.cpp/.h`: TinyUSB MIDI host link to the Grid (pot values and BU16 buttons in, rate-limited per-pot LED states out).
- `main.cpp`: picks host or device mode at boot from the USB power role.
- `MainApp.cpp/.h`: Volts mode (`PotModeActive`, `VoltsSum`, `GridLedMask`) and BU16 buttons (`OnGridButton`, applied on the audio core through a small command queue).
- `Turing.cpp/.h`: `NoteFromValue()`, which maps any 0–255 value onto the preset's note pool; manual editing (`ForceFirstBit`, `ShiftPattern`, `ResetStart`, `LoadPattern`, …).
- `Config.cpp/.h`: `saveExtra`/`loadExtra`, a second record in the config flash sector for saved patterns.
- `UI.cpp/.h`: loop lengths without 12, a fix for an out-of-bounds read of the length table at full clockwise, and hysteresis on the X knob.
- `tusb_config.h`, `CMakeLists.txt`: TinyUSB host enabled; `pico_stdio_usb` removed (this card has no CDC, and it doesn't build alongside `tinyusb_host`).

## License

GPL-3.0-or-later, the same as the upstream Turing Machine card. See [LICENSE](LICENSE).
