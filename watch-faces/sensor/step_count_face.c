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

#include <stdlib.h>
#include <stdio.h>
#include "step_count_face.h"
#include "step_counter.h"

static void _draw(void) {
    char buf[8];
    uint32_t steps = step_counter_get_today();
    if (steps > 999999) steps = 999999; // bottom row is 6 digits
    sprintf(buf, "%6lu", (unsigned long)steps);
    watch_display_text(WATCH_POSITION_BOTTOM, buf);
}

void step_count_face_setup(uint8_t watch_face_index, void ** context_ptr) {
    (void) watch_face_index;
    if (*context_ptr == NULL) {
        *context_ptr = malloc(1); // no per-face state; placeholder so Movement has a non-NULL context
    }
    // Start background step counting (and, in the emulator, the synthetic sampler). Runs once.
    step_counter_init();
}

void step_count_face_activate(void *context) {
    (void) context;
    watch_display_text_with_fallback(WATCH_POSITION_TOP_LEFT, "STP", "ST");
}

bool step_count_face_loop(movement_event_t event, void *context) {
    (void) context;
    switch (event.event_type) {
        case EVENT_ACTIVATE:
        case EVENT_TICK:
            _draw();
            break;
        case EVENT_LIGHT_BUTTON_DOWN:
            movement_illuminate_led();
            break;
        case EVENT_ALARM_LONG_PRESS:
            step_counter_reset();
            _draw();
            break;
        default:
            return movement_default_loop_handler(event);
    }
    return true;
}

void step_count_face_resign(void *context) {
    (void) context;
}
