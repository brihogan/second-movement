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

#pragma once

#include <stdint.h>
#include <stdbool.h>

/*
 * STEP COUNTER
 * A small, portable software pedometer. The detection algorithm (peak detection on the
 * accelerometer magnitude) is real and would run on hardware; only the *sampling* differs:
 *
 *   - On real hardware you would feed it samples from a FIFO/data-ready interrupt.
 *   - In the emulator (__EMSCRIPTEN__) step_counter_init() starts a JS-timer-backed interval that
 *     reads the simulated accelerometer ~16x/second, so steps accumulate regardless of which face
 *     is showing.
 *
 * Counts are kept in RAM and reset when the local calendar day changes.
 */

// Initialize the algorithm. In the emulator this also starts the background sampler. Safe to call
// more than once; only the first call has an effect.
void step_counter_init(void);

// Feed one raw accelerometer sample (counts, where ~1 g = 16000 at the ±2 g range) to the detector.
void step_counter_process_sample(int16_t x, int16_t y, int16_t z);

// Number of steps counted so far today.
uint32_t step_counter_get_today(void);

// Reset today's count to zero.
void step_counter_reset(void);
