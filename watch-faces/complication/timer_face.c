/*
 * MIT License
 *
 * Copyright (c) 2022 Andreas Nebinger, building on Wesley Ellis’ countdown_face.c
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
#include <string.h>
#include "timer_face.h"
#include "watch.h"
#include "watch_utility.h"

// Three fixed preset sets (in minutes). LIGHT cycles the set; ALARM cycles the 4 presets within it.
#define TIMER_SET_COUNT 3
#define TIMER_PRESETS_PER_SET 4
static const uint16_t _preset_minutes[TIMER_SET_COUNT][TIMER_PRESETS_PER_SET] = {
    { 1,  2,  3,  5},
    { 7, 10, 15, 20},
    {30, 45, 60, 90},
};

// Load the current set's presets into timers[0..3] (as h/m/s) and select the first one.
static void _load_set(timer_state_t *state) {
    for (uint8_t i = 0; i < TIMER_PRESETS_PER_SET; i++) {
        uint16_t mins = _preset_minutes[state->current_set][i];
        state->timers[i].unit.hours = mins / 60;
        state->timers[i].unit.minutes = mins % 60;
        state->timers[i].unit.seconds = 0;
        state->timers[i].unit.repeat = false;
    }
    state->current_timer = 0;
}

#define TIMER_PREALERT_SECONDS 10 // switch to the timer's face this many seconds before it ends

// sound sequence for a single beeping sequence
static const int8_t _sound_seq_beep[] = {BUZZER_NOTE_C8, 3, BUZZER_NOTE_REST, 3, -2, 2, BUZZER_NOTE_C8, 5, BUZZER_NOTE_REST, 25, 0};
static const int8_t _sound_seq_start[] = {BUZZER_NOTE_C8, 2, 0};

static uint8_t _beeps_to_play;    // temporary counter for ring signals playing

#define TIMER_MAX_INSTANCES 8
static uint8_t _timer_instance_count;                       // number of timer_faces in the rotation
static uint8_t _instance_face_index[TIMER_MAX_INSTANCES];   // each instance's index in watch_faces[]
static bool _instance_active[TIMER_MAX_INSTANCES];          // is each instance running or paused?

// Reveal/hide each timer in the MODE rotation: TM1 always shows; TMn shows once the previous timer
// is active (running/paused); and a running/paused timer always stays reachable (orphan safety).
static void _update_visibility(void) {
    for (uint8_t n = 0; n < _timer_instance_count && n < TIMER_MAX_INSTANCES; n++) {
        bool visible = (n == 0) || _instance_active[n - 1] || _instance_active[n];
        movement_set_face_hidden(_instance_face_index[n], !visible);
    }
}

static void _signal_callback() {
    if (_beeps_to_play) {
        _beeps_to_play--;
        watch_buzzer_play_sequence((int8_t *)_sound_seq_beep, _signal_callback);
    }
}

// "TM" label with the timer number as a digit: TM1, TM2, TM3 (T1/T2/T3 on the classic LCD).
static void _draw_label(timer_state_t *state) {
    char label[4], label_classic[3];
    sprintf(label, "TM%u", (unsigned)(state->instance + 1));
    sprintf(label_classic, "T%u", (unsigned)(state->instance + 1));
    watch_display_text_with_fallback(WATCH_POSITION_TOP_LEFT, label, label_classic);
}

static void _start(timer_state_t *state, bool with_beep) {
    if (state->timers[state->current_timer].value == 0) return;
    watch_date_time_t now = watch_rtc_get_date_time();
    state->now_ts = watch_utility_date_time_to_unix_time(now, movement_get_current_timezone_offset());
    if (state->mode == pausing)
        state->target_ts = state->now_ts + state->paused_left;
    else
        state->target_ts = watch_utility_offset_timestamp(state->now_ts, 
                                                          state->timers[state->current_timer].unit.hours, 
                                                          state->timers[state->current_timer].unit.minutes, 
                                                          state->timers[state->current_timer].unit.seconds);
    state->started_ts = state->now_ts;
    state->mode = running;
    if (state->instance < TIMER_MAX_INSTANCES) _instance_active[state->instance] = true;
    _update_visibility(); // reveal the next timer now that this one is active
    // Wake the face ~10 s before the end so it can come to the foreground for the final countdown;
    // if the timer is shorter than that, just wake at the end. The handler reschedules for the end.
    uint32_t wake_ts = state->target_ts;
    if (state->target_ts - state->now_ts > TIMER_PREALERT_SECONDS) wake_ts = state->target_ts - TIMER_PREALERT_SECONDS;
    watch_date_time_t wake_dt = watch_utility_date_time_from_unix_time(wake_ts, movement_get_current_timezone_offset());
    movement_schedule_background_task_for_face(state->watch_face_index, wake_dt);
    if (with_beep) watch_buzzer_play_sequence((int8_t *)_sound_seq_start, NULL);
}

static void _draw(timer_state_t *state, uint8_t subsecond) {
    char bottom_time[10];
    char timer_id[3];
    uint32_t delta;
    div_t result;
    uint8_t h, min, sec;

    switch (state->mode) {
        case pausing:
            if (state->pausing_seconds % 2)
                watch_clear_indicator(WATCH_INDICATOR_BELL);
            else
                watch_set_indicator(WATCH_INDICATOR_BELL);
            if (state->pausing_seconds != 1)
                // not 1st iteration (or 256th): do not write anything
                return;
            // fall through
        case running:
            delta = state->target_ts - state->now_ts;
            result = div(delta, 60);
            sec = result.rem;
            result = div(result.quot, 60);
            min = result.rem;
            h = result.quot;
            sprintf(bottom_time, "%02u%02u%02u", h, min, sec);
            watch_set_indicator(WATCH_INDICATOR_BELL);
            break;
        case setting:
            if (state->settings_state == 1) {
                // ask it the current timer shall be erased
                sprintf(bottom_time, "CLEAR%c", state->erase_timer_flag ? 'y' : 'n');
                watch_clear_colon();
            } else if (state->settings_state == 5) {
                sprintf(bottom_time, " LOOP%c", state->timers[state->current_timer].unit.repeat ? 'y' : 'n');
                watch_clear_colon();
            } else {
                sprintf(bottom_time, "%02u%02u%02u", state->timers[state->current_timer].unit.hours,
                        state->timers[state->current_timer].unit.minutes,
                        state->timers[state->current_timer].unit.seconds);
                watch_set_colon();
            }
            break;
        case waiting:
            if (state->summary_ticks) {
                // briefly show the set's range: first and last preset minutes, e.g. "01  05"
                sprintf(bottom_time, "%02u  %02u", _preset_minutes[state->current_set][0],
                        _preset_minutes[state->current_set][TIMER_PRESETS_PER_SET - 1]);
                watch_clear_colon();
            } else {
                sprintf(bottom_time, "%02u%02u%02u", state->timers[state->current_timer].unit.hours,
                        state->timers[state->current_timer].unit.minutes,
                        state->timers[state->current_timer].unit.seconds);
                watch_set_colon();
            }
            break;
    }

    sprintf(timer_id, "%2u", state->current_set + 1); // top-right shows the set number (1-3)
    if (state->mode == setting && subsecond % 2) {
        // blink the current settings value
        if (state->settings_state == 0) timer_id[0] = timer_id[1] = ' ';
        else if (state->settings_state == 1 || state->settings_state == 5) bottom_time[5] = ' ';
        else bottom_time[(state->settings_state - 1) * 2 - 2] = bottom_time[(state->settings_state - 1) * 2 - 1] = ' ';
    }
    watch_display_text_with_fallback(WATCH_POSITION_BOTTOM, bottom_time, bottom_time);

    // After the timer has been running for 3 seconds, show the current time of day in the
    // top row (custom LCD only); the countdown keeps running below and the bell indicator
    // shows a timer is armed. Before that (or when paused/stopped) show the TMx label + slot.
    if (state->mode == running && (state->now_ts - state->started_ts) >= 3) {
        // Top-left 3-cell group: timer number in the leftmost cell, then the hour in the right two
        // cells. Minutes go in the top-right group.
        char top_hour[4], top_min[3];
        unsigned tnum = (unsigned)(state->instance + 1);
        watch_date_time_t clock_now = movement_get_local_date_time(); // local time, matching the clock face
        // Flash the timer number on/off each second so it reads as a label, not part of the time.
        bool show_num = (clock_now.unit.second % 2) == 0;
        if (movement_clock_mode_24h()) {
            watch_clear_indicator(WATCH_INDICATOR_PM);
            if (show_num) sprintf(top_hour, "%u%02u", tnum, clock_now.unit.hour);
            else          sprintf(top_hour, " %02u", clock_now.unit.hour);
        } else {
            if (clock_now.unit.hour >= 12) watch_set_indicator(WATCH_INDICATOR_PM);
            else watch_clear_indicator(WATCH_INDICATOR_PM);
            watch_utility_convert_to_12_hour(&clock_now);
            if (show_num) sprintf(top_hour, "%u%2u", tnum, clock_now.unit.hour);
            else          sprintf(top_hour, " %2u", clock_now.unit.hour);
        }
        sprintf(top_min, "%02u", clock_now.unit.minute);
        // _with_fallback is required here: the plain watch_display_text() only writes 2 chars to
        // TOP_LEFT and drops the 3rd, but the custom LCD's 3-digit group needs all 3 (the rightmost
        // maps to display index 10).
        watch_display_text_with_fallback(WATCH_POSITION_TOP_LEFT, top_hour, top_hour);
        watch_display_text(WATCH_POSITION_TOP_RIGHT, top_min);
    } else {
        watch_clear_indicator(WATCH_INDICATOR_PM);
        _draw_label(state);
        watch_display_text_with_fallback(WATCH_POSITION_TOP_RIGHT, timer_id, timer_id);
    }

    // set lap indicator when we have a looping timer
    if (state->timers[state->current_timer].unit.repeat) watch_set_indicator(WATCH_INDICATOR_LAP);
    else watch_clear_indicator(WATCH_INDICATOR_LAP);
}

static void _reset(timer_state_t *state) {
    state->mode = waiting;
    movement_cancel_background_task_for_face(state->watch_face_index);
    watch_clear_indicator(WATCH_INDICATOR_BELL);
    if (state->instance < TIMER_MAX_INSTANCES) _instance_active[state->instance] = false;
    _update_visibility(); // hide the next timer again if it isn't running on its own
}

static void _set_next_valid_timer(timer_state_t *state) {
    if ((state->timers[state->current_timer].value & 0xFFFFFF) == 0) {
        uint8_t i = state->current_timer;
        do {
            i = (i + 1) % TIMER_SLOTS;
        } while ((state->timers[i].value & 0xFFFFFF) == 0 && i != state->current_timer);
        state->current_timer = i;
    }
}

static void _resume_setting(timer_state_t *state) {
    state->settings_state = 0;
    state->mode = waiting;
    movement_request_tick_frequency(1);
    _set_next_valid_timer(state);
}

static void _settings_increment(timer_state_t *state) {
    switch(state->settings_state) {
        case 0:
            state->current_timer = (state->current_timer + 1) % TIMER_SLOTS;
            break;
        case 1:
            state->erase_timer_flag ^= 1;
            break;
        case 2:
            state->timers[state->current_timer].unit.hours = (state->timers[state->current_timer].unit.hours + 1) % 24;
            break;
        case 3:
            state->timers[state->current_timer].unit.minutes = (state->timers[state->current_timer].unit.minutes + 1) % 60;
            break;
        case 4:
            state->timers[state->current_timer].unit.seconds = (state->timers[state->current_timer].unit.seconds + 1) % 60;
            break;
        case 5:
            state->timers[state->current_timer].unit.repeat ^= 1;
            break;
        default:
            // should never happen
            break;
    }
    return;
}

static void _abort_quick_cycle(timer_state_t *state) {
    if (state->quick_cycle) {
        state->quick_cycle = false;
        movement_request_tick_frequency(4);
    }
}

static inline bool _check_for_signal() {
    if (_beeps_to_play) {
        _beeps_to_play = 0;
        return true;
    }
    return false;
}

void timer_face_setup(uint8_t watch_face_index, void ** context_ptr) {

    if (*context_ptr == NULL) {
        *context_ptr = malloc(sizeof(timer_state_t));
        timer_state_t *state = (timer_state_t *)*context_ptr;
        memset(*context_ptr, 0, sizeof(timer_state_t));
        state->watch_face_index = watch_face_index;
        state->instance = _timer_instance_count++;
        if (state->instance < TIMER_MAX_INSTANCES) {
            _instance_face_index[state->instance] = watch_face_index;
            _instance_active[state->instance] = false;
        }
        state->current_set = 0;
        _load_set(state); // start on set 1 (1/2/3/5 min)
        _update_visibility(); // initially only TM1 shows; the rest stay hidden until revealed
    }
}

void timer_face_activate(void *context) {
    timer_state_t *state = (timer_state_t *)context;
    _draw_label(state);
    watch_set_colon();
    if(state->mode == running) {
        watch_date_time_t now = watch_rtc_get_date_time();
        state->now_ts = watch_utility_date_time_to_unix_time(now, movement_get_current_timezone_offset());
        watch_set_indicator(WATCH_INDICATOR_BELL);
    } else {
        state->pausing_seconds = 1;
        _beeps_to_play = 0;
    }
}

bool timer_face_loop(movement_event_t event, void *context) {
    timer_state_t *state = (timer_state_t *)context;
    uint8_t subsecond = event.subsecond;

    // Two-button chord: holding MODE + ALARM together resets the current timer. There's no chord
    // event, so we detect it on whichever button goes down while the other is already held, then
    // swallow both buttons' normal actions (navigation / start / pause) until both are released.
    // We count two releases (one per button) rather than checking pin state, so it works even when
    // the emulator's WR button releases both at the same instant.
    switch (event.event_type) {
        case EVENT_MODE_BUTTON_DOWN:
            if (HAL_GPIO_BTN_ALARM_read()) { _reset(state); state->chord_active = true; state->chord_releases = 2; _draw(state, subsecond); return true; }
            break;
        case EVENT_ALARM_BUTTON_DOWN:
            if (HAL_GPIO_BTN_MODE_read()) { _reset(state); state->chord_active = true; state->chord_releases = 2; _draw(state, subsecond); return true; }
            break;
        case EVENT_MODE_LONG_PRESS:
        case EVENT_ALARM_LONG_PRESS:
            if (state->chord_active) return true; // swallow the long-press, but it isn't a release
            break;
        case EVENT_MODE_BUTTON_UP:
        case EVENT_MODE_LONG_UP:
        case EVENT_ALARM_BUTTON_UP:
        case EVENT_ALARM_LONG_UP:
            if (state->chord_active) {
                if (state->chord_releases) state->chord_releases--;
                if (state->chord_releases == 0) state->chord_active = false;
                return true; // swallow the release while the chord is engaged
            }
            break;
        default:
            break;
    }

    switch (event.event_type) {
        case EVENT_ACTIVATE:
            if (state->should_ring) {
                // ring now, after the face switch's mode-change note, so it isn't cut off
                state->should_ring = false;
                _beeps_to_play = 4;
                watch_buzzer_play_sequence((int8_t *)_sound_seq_beep, _signal_callback);
            }
            if (state->should_flash) {
                // set up the end-of-timer bell flash here (after resign cleared expiry_flash):
                // 10 toggles at 2 Hz = flash for 5 s, twice as fast as the paused 1 Hz blink.
                state->should_flash = false;
                state->expiry_flash = 10;
                movement_request_tick_frequency(2);
            }
            _draw(state, event.subsecond);
            break;
        case EVENT_TICK:
            if (state->mode == running) state->now_ts++;
            else if (state->mode == pausing) state->pausing_seconds++;
            else if (state->quick_cycle) {
                if (HAL_GPIO_BTN_ALARM_read()) {
                    _settings_increment(state);
                    subsecond = 0;
                } else _abort_quick_cycle(state);
            }
            if (state->summary_ticks) {
                // count down the LIGHT-press set-range summary, then drop back to 1 Hz
                state->summary_ticks--;
                if (state->summary_ticks == 0) movement_request_tick_frequency(1);
            }
            _draw(state, subsecond);
            if (state->expiry_flash) {
                // flash the bell every half second after the timer ends, then stop and go back to 1 Hz
                state->expiry_flash--;
                if (state->expiry_flash & 1) watch_set_indicator(WATCH_INDICATOR_BELL);
                else watch_clear_indicator(WATCH_INDICATOR_BELL);
                if (state->expiry_flash == 0) movement_request_tick_frequency(1);
            }
            break;
        case EVENT_LIGHT_BUTTON_DOWN:
            switch (state->mode) {
                case pausing:
                case running:
                    movement_illuminate_led();
                    break;
                case setting:
                    if (state->erase_timer_flag) {
                        state->timers[state->current_timer].value = 0;
                        state->erase_timer_flag = false;
                    }
                    state->settings_state = (state->settings_state + 1) % 6;
                    if (state->settings_state == 1 && state->timers[state->current_timer].value == 0) state->settings_state = 2;
                    else if (state->settings_state == 5 && (state->timers[state->current_timer].value & 0xFFFFFF) == 0) state->settings_state = 0;
                    break;
                default:
                    break;
            }
            _draw(state, event.subsecond);
            break;
        case EVENT_LIGHT_BUTTON_UP:
            if (state->mode == waiting) {
                // cycle the preset set (1-3), show its range for ~1 s, then settle on its first preset
                state->current_set = (state->current_set + 1) % TIMER_SET_COUNT;
                _load_set(state);
                state->summary_ticks = TIMER_PRESETS_PER_SET; // 4 ticks at 4 Hz ≈ 1 s
                movement_request_tick_frequency(4);
                _draw(state, event.subsecond);
            }
            break;
        case EVENT_ALARM_BUTTON_UP:
            _abort_quick_cycle(state);
            if (_check_for_signal()) break;;
            switch (state->mode) {
                case running:
                    state->mode = pausing;
                    state->pausing_seconds = 0;
                    state->paused_left = state->target_ts - state->now_ts;
                    movement_cancel_background_task();
                    break;
                case pausing:
                    _start(state, false);
                    break;
                case waiting:
                    // cycle through the 4 presets in the current set
                    state->current_timer = (state->current_timer + 1) % TIMER_PRESETS_PER_SET;
                    break;
                case setting:
                    _settings_increment(state);
                    subsecond = 0;
                    break;
            }
            _draw(state, subsecond);
            break;
        case EVENT_LIGHT_LONG_PRESS:
            // Presets are fixed now, so the old programmable settings mode is no longer entered.
            // (This dead branch keeps _resume_setting referenced.)
            if (state->mode == setting) _resume_setting(state);
            _draw(state, event.subsecond);
            break;
        case EVENT_BACKGROUND_TASK: {
            watch_date_time_t now_dt = watch_rtc_get_date_time();
            uint32_t now_ts = watch_utility_date_time_to_unix_time(now_dt, movement_get_current_timezone_offset());
            if (state->mode == running && (int32_t)(state->target_ts - now_ts) > 1) {
                // Pre-alert: ~10 s left. Bring this timer's face to the foreground so the final
                // countdown is visible, then reschedule the wake for the actual end.
                watch_date_time_t end_dt = watch_utility_date_time_from_unix_time(state->target_ts, movement_get_current_timezone_offset());
                movement_schedule_background_task_for_face(state->watch_face_index, end_dt);
                movement_move_to_face(state->watch_face_index);
            } else {
                // Timer finished. Jump to this timer's face so it's clear which one (TM#) went off.
                // The face switch plays a mode-change note that would cut off a beep started here, so
                // defer the alarm until EVENT_ACTIVATE (after the switch) via should_ring.
                _reset(state);
                if (state->timers[state->current_timer].unit.repeat) {
                    _start(state, false); // repeat timer just restarts, no flash
                } else {
                    state->should_flash = true; // flash the bell when we (re)activate this face
                }
                state->should_ring = true;
                movement_move_to_face(state->watch_face_index);
            }
            break;
        }
        case EVENT_ALARM_LONG_PRESS:
            switch(state->mode) {
                case setting:
                    switch (state->settings_state) {
                        case 0:
                            state->current_timer = 0;
                            break;
                        case 2:
                        case 3:
                        case 4:
                            state->quick_cycle = true;
                            movement_request_tick_frequency(8);
                            break;
                        default:
                            break;
                    }
                    break;
                case waiting:
                    _start(state, true);
                    break;
                case pausing:
                case running:
                    _reset(state);
                    if (movement_button_should_sound()) watch_buzzer_play_note(BUZZER_NOTE_C7, 50);
                    break;
                default:
                    break;
            }
            _draw(state, event.subsecond);
            break;
        case EVENT_ALARM_LONG_UP:
            _abort_quick_cycle(state);
            break;
        case EVENT_MODE_LONG_PRESS:
        case EVENT_TIMEOUT:
            _abort_quick_cycle(state);
            movement_move_to_face(0);
            break;
        default:
            movement_default_loop_handler(event);
            break;
    }

    return true;
}

void timer_face_resign(void *context) {
    timer_state_t *state = (timer_state_t *)context;
    if (state->mode == setting) {
        state->settings_state = 0;
        state->mode = waiting;
    }
    state->expiry_flash = 0; // stop any in-progress end-of-timer bell flash
    state->summary_ticks = 0; // and any in-progress set-range summary
}
