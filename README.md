About this fork
===============

This is my fork of [joeycastillo/second-movement](https://github.com/joeycastillo/second-movement),
the firmware for the [Sensor Watch](https://www.sensorwatch.net) — a replacement movement for the
Casio F-91W built on a SAM L22 (Cortex-M0+, 32 KB RAM). All the work described in this section is
mine; everything else in this repository is upstream's. The upstream README follows below.

My changes, oldest first:

**`movement`: hide watch faces from the MODE rotation**
([`movement.c`](movement.c), [`movement.h`](movement.h)) — a 32-bit mask in the global state plus
`movement_set_face_hidden()`, so a complication can take itself out of the MODE-button cycle and put
itself back. Lets a face present a variable number of entries without the user paging past unused
ones. The skip loop is bounded by the face count so the watch still advances if everything is hidden.

**`timer_face`: fixed preset sets, multiple timers, pre-alert, chord reset**
([`watch-faces/complication/timer_face.c`](watch-faces/complication/timer_face.c)) — the largest
change. Replaces the programmable timer slots with three fixed preset sets (1/2/3/5, 7/10/15/20,
30/45/60/90 minutes) reachable in two presses. Several `timer_face` entries in `watch_faces[]` now
cooperate rather than sharing one identity: each takes an instance number at setup, labels itself
TM1/TM2/TM3, and uses the hidden-face mask so TM*n* only appears once TM*n-1* is running — the
rotation grows as you start timers and shrinks as you stop them, and a running timer can never be
stranded behind a hidden face. The background wake is scheduled 10 s early so the face can come
forward for the final countdown before rescheduling for the real end. MODE+ALARM resets the current
timer; since Movement has no chord event, the chord is detected when either button goes down while
the other is held, then both buttons' normal actions are swallowed until two releases arrive —
counting releases rather than reading pin state keeps it correct when both buttons come up in the
same instant.

**Simulator: synthetic accelerometer and usable buttons**
([`watch-library/shared/driver/lis2dw.c`](watch-library/shared/driver/lis2dw.c),
[`watch-library/simulator/shell.html`](watch-library/simulator/shell.html)) — the emulator had no
accelerometer at all: `lis2dw_get_raw_reading()` returned an uninitialized struct unless
`I2C_SERCOM` was defined, so motion-driven faces couldn't be exercised in the browser. Under
`__EMSCRIPTEN__` the driver now reads a JS motion generator in the same raw counts the real part
reports (~1 g = 16000 at ±2 g), and the page gains Still/Walk/Run modes with a cadence slider. Also
enlarges the SVG button hit areas and wires the case's "WR" badge to press MODE+ALARM together,
which is the only practical way to test a two-button chord in a browser.

**Step counter: software pedometer and `STP` face**
([`watch-faces/sensor/step_counter.c`](watch-faces/sensor/step_counter.c),
[`watch-faces/sensor/step_count_face.c`](watch-faces/sensor/step_count_face.c)) — integer-only peak
detection on accelerometer magnitude: an exponential moving average tracks the gravity component,
and a stride is counted when the deviation crosses a threshold, with hysteresis on the way down and
a minimum sample gap capping cadence near 4 steps/s. Keeping the DC estimate adaptive means it
doesn't care how the watch is oriented. Sampling is the only part behind an `ifdef` — Movement has
no high-rate background hook, so in the emulator the detector runs off a 16 Hz interval; on hardware
you'd call `step_counter_process_sample()` from a FIFO or data-ready interrupt and the detection code
is unchanged.

**`movement_config.h`** is my own device configuration, not a change anyone else should take as-is.

### Status and honest caveats

- Builds clean (no errors, no new warnings) for `BOARD=sensorwatch_pro DISPLAY=custom` against
  current upstream `main`.
- Developed and exercised in the **Emscripten emulator**, not on hardware. The step detection
  thresholds are tuned against the simulator's synthetic waveform and would need real on-wrist
  tuning; they're named constants at the top of `step_counter.c` for that reason.
- Not submitted upstream. The timer rework is opinionated and removes the programmable slots, so
  it suits my wrist rather than everyone's.

Try it in a browser with [emscripten](https://emscripten.org/) installed:

```
git submodule update --init --recursive
emmake make BOARD=sensorwatch_pro DISPLAY=custom
```

Then serve `build-sim/firmware.html` and press MODE to reach TM1 or STP.

---

Second Movement
===============

This is the successor refactor of the Movement firmware for [Sensor Watch](https://www.sensorwatch.net).


Getting dependencies
-------------------------
You will need to install [the GNU Arm Embedded Toolchain](https://developer.arm.com/tools-and-software/open-source-software/developer-tools/gnu-toolchain/gnu-rm/downloads/) to build projects for the watch. If you're using Debian or Ubuntu, it should be sufficient to `apt install gcc-arm-none-eabi`.

You will need to fetch the git submodules for this repository too, with `git submodule update --init --recursive` 


Building Second Movement
----------------------------
You can build the default watch firmware with:

```
make BOARD=board_type DISPLAY=display_type
```

where `board_type` is any of:
- sensorwatch_pro
- sensorwatch_green  
- sensorwatch_red (also known as Sensor Watch Lite)
- sensorwatch_blue

and `display_type` is any of:
- classic
- custom

Optionally you can set the watch time when building the firmware using `TIMESET=minute`. 

`TIMESET` can be defined as:
- `year` = Sets the year to the PC's
- `day` = Sets the default time down to the day (year, month, day)
- `minute` = Sets the default time down to the minute (year, month, day, hour, minute)


If you'd like to modify which faces are built and included in the firmware, edit `movement_config.h`. You will get a compilation error if you enable more faces than the watch can store.

When you change `BOARD` or `DISPLAY`, run `make clean` before building again, or the display may come out garbled.

Installing firmware to the watch
----------------------------
To install the firmware onto your Sensor Watch board, plug the watch into your USB port and double tap the tiny Reset button on the back of the board. You should see the LED light up red and begin pulsing. (If it does not, make sure you didn’t plug the board in upside down). Once you see the `WATCHBOOT` drive appear on your desktop, type `make install`. This will convert your compiled program to a UF2 file, and copy it over to the watch.

If you want to do this step manually, copy `/build/firmware.uf2` to your watch. 


Emulating the firmware
----------------------------
You may want to test out changes in the emulator first. To do this, you'll need to install [emscripten](https://emscripten.org/), then run:

```
emmake make BOARD=sensorwatch_red DISPLAY=classic
python3 -m http.server -d build-sim
```

Finally, visit [firmware.html](http://localhost:8000/firmware.html) to see your work.
