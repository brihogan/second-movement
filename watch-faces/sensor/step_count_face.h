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

/*
 * STEP COUNT face
 * Displays the number of steps counted today. Steps are counted in the background by the
 * step_counter module (see step_counter.h), so the count accrues no matter which face is showing.
 *
 *  - Top row: "STP" (custom LCD) / "ST" (classic).
 *  - Bottom row: today's step count.
 *  - Long-press ALARM: reset today's count to zero.
 *
 * NOTE: real step counting needs the physical accelerometer. In the emulator the count is driven by
 * the synthetic motion generator in the page (Still / Walk / Run controls).
 */

#include "movement.h"

void step_count_face_setup(uint8_t watch_face_index, void ** context_ptr);
void step_count_face_activate(void *context);
bool step_count_face_loop(movement_event_t event, void *context);
void step_count_face_resign(void *context);

#define step_count_face ((const watch_face_t){ \
    step_count_face_setup, \
    step_count_face_activate, \
    step_count_face_loop, \
    step_count_face_resign, \
    NULL, \
})
