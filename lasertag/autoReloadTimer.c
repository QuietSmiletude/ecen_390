
#include "autoReloadTimer.h"
#include "sound.h"

#include <stdio.h>
#include <stdbool.h>

volatile static bool reloadTimerStart;
volatile static uint32_t count;
// 2 states for the state machine
volatile static enum state_t {
    idle_st,
    run_st
} current_state;

// Need to init things. 
void autoReloadTimer_init() {
    reloadTimerStart = false;
    current_state = idle_st;
}

// Standard tick function.
void autoReloadTimer_tick() {
    switch(current_state) {
        case idle_st:
            // stay in idle state until timer is started
            if (reloadTimerStart) {
                count = AUTO_RELOAD_EXPIRE_VALUE - 1;
                current_state = run_st;
            }
            break;
        case run_st:
            // stay in run state until counter is up
            if (count <= 0) {
                reloadTimerStart = false;
                sound_setVolume(sound_mediumHighVolume_e);
                sound_playSound(sound_gunReload_e);
                current_state = idle_st;
            }
            break;
        default:
        current_state = idle_st;
    }
    switch(current_state) {
        case idle_st:
            break;
        case run_st:
            count--;
            break;
        default:
            current_state = idle_st;
    }
}

// Calling this starts the timer.
void autoReloadTimer_start() {
    reloadTimerStart = true;
}

// Returns true if the timer is currently running.
bool autoReloadTimer_running() {
    return reloadTimerStart;
}

// Disables the autoReloadTimer and re-initializes it.
void autoReloadTimer_cancel() {
    autoReloadTimer_init();
}

