/*
 * MIT License
 *
 * Copyright (c) 2026 Sensor Watch contributors
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <math.h>
#include "step_counter.h"
#include "lis2dw.h"
#include "movement.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/eventloop.h>
#endif

// Detection tunables, in raw accelerometer counts (~1 g = 16000 at the ±2 g range). These are tuned
// for the emulator's synthetic walking waveform; real hardware would need on-wrist tuning.
#define STEP_SAMPLE_HZ      16     // background sampling rate in the emulator
#define STEP_THRESHOLD      3000   // deviation from gravity that marks a step peak (~0.19 g)
#define STEP_RELEASE        1500   // must fall back below this before the next peak (hysteresis)
#define STEP_MIN_SAMPLES    4      // min samples between steps (caps cadence ~4 steps/sec at 16 Hz)
#define STEP_AVG_SHIFT      4      // EMA factor for the gravity (DC) estimate

static uint32_t _steps_today = 0;
static int32_t _avg = 16000;       // running estimate of the gravity magnitude
static bool _above = false;        // currently above the peak threshold?
static uint32_t _samples_since_step = STEP_MIN_SAMPLES;
static uint8_t _last_day = 0xFF;
static bool _initialized = false;

void step_counter_process_sample(int16_t x, int16_t y, int16_t z) {
    int32_t mag = (int32_t)sqrtf((float)x * x + (float)y * y + (float)z * z);
    _avg += (mag - _avg) >> STEP_AVG_SHIFT;
    int32_t ac = mag - _avg; // deviation from gravity; one positive peak per stride

    if (_samples_since_step < 0xFFFFFFFFu) _samples_since_step++;

    if (!_above && ac > STEP_THRESHOLD) {
        _above = true;
        if (_samples_since_step >= STEP_MIN_SAMPLES) {
            // Roll over to a new day before counting this step.
            watch_date_time_t now = movement_get_local_date_time();
            if (now.unit.day != _last_day) {
                _last_day = now.unit.day;
                _steps_today = 0;
            }
            _steps_today++;
            _samples_since_step = 0;
        }
    } else if (_above && ac < STEP_RELEASE) {
        _above = false;
    }
}

uint32_t step_counter_get_today(void) {
    return _steps_today;
}

void step_counter_reset(void) {
    _steps_today = 0;
}

#ifdef __EMSCRIPTEN__
static void _sim_sample_cb(void *userData) {
    (void) userData;
    lis2dw_reading_t r = lis2dw_get_raw_reading();
    step_counter_process_sample(r.x, r.y, r.z);
}
#endif

void step_counter_init(void) {
    if (_initialized) return;
    _initialized = true;
#ifdef __EMSCRIPTEN__
    // Movement has no high-rate background sampling hook (the advisory runs only once a minute and
    // tick events go only to the active face), so in the emulator we drive the detector from a
    // JS-timer-backed interval. This makes steps accumulate on ANY face, mirroring what a
    // FIFO/interrupt-driven sampler would do on real hardware.
    emscripten_set_interval(_sim_sample_cb, 1000.0 / STEP_SAMPLE_HZ, NULL);
#endif
}
