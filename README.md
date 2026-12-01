# LARP 300 — LARC-style remote for the Lexicon 300

A VST3 / AU / standalone editor for the Lexicon 300 (V3.x firmware), laid out after the
LARC remote that shipped with the 300L: 2-line main display with L/R headroom LEDs,
PROG/REG, 1–0 keypad, BANK · SETUP/VAR · STO · CTRL · MACH · MUTE · ENTER · PAGE,
slider display line, six sliders and six slider display keys.

## Build

    git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git external/JUCE
    cmake -B build -G Xcode
    cmake --build build --config Release --target LARP300_VST3 LARP300_AU LARP300_Standalone

Plugins are copied to `~/Library/Audio/Plug-Ins/{VST3,Components}`. The standalone app is in
`build/LARP300_artefacts/Release/Standalone/`.

## Hooking up the 300

1. Pick the MIDI IN/OUT ports wired to the 300 in the strip under the console, and set SYS CH
   to the 300's MIDI System channel (CTRL → MIDI page on the 300).
2. On the 300 set Automation Mode to **SYSEX** if you want front-panel moves to show up in the
   plugin (and be recorded as DAW automation).
3. RESYNC reads the current setup, effects and values from the unit.

The plugin opens the hardware port itself, so it does not depend on the DAW's SysEx routing.
"ALSO VIA DAW MIDI OUT" additionally sends everything out of the plugin's MIDI output.
Run only one instance per 300.

## Tests

    cmake --build build --config Release --target LARP300Tests LARP300HwTest
    ctest --test-dir build -C Release                  # offline: parser/encoder vs bytes captured from a real 300
    build/LARP300HwTest_artefacts/Release/LARP300HwTest --list
    build/LARP300HwTest_artefacts/Release/LARP300HwTest --port 10 --ch 1 [--tables] [--write] [--nrpn] [--library]

`LARP300HwTest` runs the real processor against the unit: inquiry, resync, single reads vs the bulk
dump, value strings, idle keepalive. `--tables` compares every limit the 300 reports with M300Data;
`--write` nudges one small and one wide-range Effect A parameter by one step and restores them.
`--library` captures the running state the way SAVE CURRENT does; with `--write` it edits one effect
parameter, captures, recalls the snapshot, re-captures, compares all values, then restores the edit.
New reply captures (`--verbose` prints the log) go in `tests/Fixtures.h`.

## Using the console

| Key | Action |
| --- | --- |
| SETUP | Setup mode. Page 1: PRE/REG sliders cue a setup, ENTER loads it; EFA/EFB; SOFT = the 300 soft knob. Pressing SETUP again toggles VAR (values under the slider names). |
| PROG / REG | Program mode for the current machine. Press again to step through the bank; BANK jumps banks; a keypad digit loads that program in the bank. |
| PAGE | Next page. PAGE then a digit jumps to that page. |
| Slider keys | Select a slider (name + value in the main display). Press again for vernier (fine) mode on wide-range parameters. |
| CTRL | Control mode (I/O, emphasis/SCMS, bypass/load, MIDI, maps, units, levels). |
| MACH / MUTE | Toggle machine A/B (split setups) / bypass the current machine. |
| Keypad + ENTER | In Setup page 1: type 101–325 (presets) or 1–50 (registers). Elsewhere: type a raw value for the selected slider. |

Clicking the main display lets you override the detected algorithm (useful for effects loaded
from registers if auto-detection fails). Keyboard: digits, Return, Esc, P/PgDn (page),
arrows (select / nudge, Shift = ×10), Tab (MACH).

## Preset browser, favorites and saved presets

BROWSE (or B) opens the browser. SETUPS and EFFECTS list the factory presets with the manual's
descriptions. SAVED lists presets saved on this computer. Tab cycles the three tabs. Type to search.

- **Favorites:** click the star at the right of a row (or in the detail pane, or press Cmd+D).
  The star next to the tabs shows favorites only.
- **SAVE CURRENT** (Cmd+S) reads the 300's running state and saves it to the library: the setup
  it is based on, config, effect selections, every Setup and Mod parameter, and every parameter of
  the running effect(s). That is about 70 values, read in about a second.
- **RECALL** loads the base setup (discarding edits on the unit), sets config and effects if they
  differ, then sends every saved value. Mod patches go before effect parameters so a patch can't
  overwrite them. Verified on the hardware with `LARP300HwTest --library --write`.
- Files are plain JSON in `~/Library/Application Support/LARP300/Library/`, one per preset, so
  they can be copied, backed up or put under version control. Favorites are in `favorites.json`
  next to that folder. Set `LARP300_LIBRARY_ROOT` to use a different folder.
- Saved presets live on the computer, not in the 300's registers. A preset based on a register
  (REG 1-50) needs that register to still hold the same thing when you recall it.

## DAW automation

Exposed parameters: Setup Select, Soft Knob, Bypass A/B, input levels/balances, mixes,
cascade feedback, LFO rate, and 34 effect slots per machine ("FX A 00"…). Effect slot text
follows whatever algorithm is running (e.g. `RTM 2.0s`). Restoring a session does **not**
send anything to the 300; press SEND ALL to push the saved state.

## Known limits / untested assumptions

Written from the published MIDI spec without hardware at hand. Use MIDI LOG to see traffic.

- Verified on a V3 unit: value/limit/count replies are class 2 messages with subclass 1/2/3
  (`F0 06 03 2c sd pp LSB MSB F7`); a Param Set carries its value **MSB first**; limits are
  value counts (max + 1); the 300 answers the device inquiry only on its system channel (not 7F),
  sends nothing unprompted (LARP polls every 5 s), and NACKs meter requests.
- Values travel as two 7-bit bytes (max 16383), so Dual Delays times above that can't be sent.
- The headroom meters stay dark: the unit NACKs or ignores meter requests.
- The main display is built by LARP from parameter data; the 300 does not send its own LCD
  contents over MIDI (the spec's display messages are for Lexicon's Mac GUI only).
- Name/value strings are only requested for Effect A/B and short Setup strings; other string
  requests make the 300 show "MIDI GENERAL ERROR", so LARP formats those values itself.
- The internal order of effect presets (for fallback names) is assumed; the 300's own name
  strings are used whenever it answers.
- STO (storing registers) is not available over MIDI — store on the 300's front panel.
