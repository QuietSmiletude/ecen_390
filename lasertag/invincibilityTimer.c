
#include "invincibilityTimer.h"
#include "sound.h"
#include "detector.h"

#include <stdio.h>
#include <stdbool.h>
#define TICK_COUNT 100000
volatile static bool invinicibleTimerStart;
volatile static uint32_t count;
volatile static uint32_t time; 
// 2 states for the state machine
volatile static enum state_t {
    idle_st,
    run_st
} current_state;

// Need to init things. 
void invincibilityTimer_init() {
    invinicibleTimerStart = false;
    current_state = idle_st;
}

// Standard tick function.
void invincibilityTimer_tick() {
    // State Transition
    switch(current_state) {
        case idle_st:
        // if we start the timer, decrement ticks and ignore hits
            if (invinicibleTimerStart) {
                count = time - 1;
                detector_ignoreAllHits(true);
                current_state = run_st;
            }
            break;
        case run_st:
        //after 5 seconds, stop ignoring hits and go back to idle
            if (count <= 0) {
                detector_ignoreAllHits(false);
                invinicibleTimerStart = false;
                current_state = idle_st;
            }
            break;
        default:
        current_state = idle_st;
    }
    // State Actions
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
void invincibilityTimer_start(uint32_t seconds) {
    time = seconds * TICK_COUNT;
    invinicibleTimerStart = true;
}

// Returns true if the timer is currently running.
bool invincibilityTimer_running() {
    return invinicibleTimerStart;
}

// Disables the autoReloadTimer and re-initializes it.
void invincibilityTimer_cancel() {
    invincibilityTimer_init();
}

