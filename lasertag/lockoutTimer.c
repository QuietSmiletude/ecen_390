#include "lockoutTimer.h"
#include "intervalTimer.h"
#include "buttons.h"
#include "utils.h"
#include <stdio.h>
#include <stdbool.h>

// The lockoutTimer is active for 1/2 second once it is started.
// It is used to lock-out the detector once a hit has been detected.
// This ensures that only one hit is detected per 1/2-second interval.

#define MS_DELAY 300

volatile static bool lockoutStart;
volatile static int32_t count;

// 2 states for the state machine
volatile static enum state_t {
    idle_st,
    run_st
} current_state;

// Perform any necessary inits for the lockout timer.
void lockoutTimer_init() {
    lockoutStart = false;
    current_state = idle_st;
}

// Standard tick function.
void lockoutTimer_tick() {

    // Perform state transition and update.
    switch(current_state) {
        case idle_st:
			// go to run_st if lockoutStart is true
            if (lockoutStart) {
                count = LOCKOUT_TIMER_EXPIRE_VALUE - 1;
                current_state = run_st;
            }
            break;
        case run_st:
			// remain in run_st and go back to idle_st after timer is done
            if (count <= 0) {
                lockoutStart= false;
                current_state = idle_st;
            }
            break;
        default:
            // print an error message here.
            break;
    }
  
    // Perform state action.
    switch(current_state) {
        case idle_st:
            break;
        case run_st:
            count--;
            break;
        default:
            // print an error message here.
            break;
    }  
}

// Calling this starts the timer.
void lockoutTimer_start() {
    lockoutStart = true;
}

// Returns true if the timer is running.
bool lockoutTimer_running() {
    return lockoutStart; // start is only true when current_state is run_st
}

// Test function assumes interrupts have been completely enabled and
// lockoutTimer_tick() function is invoked by isr_function().
// Prints out pass/fail status and other info to console.
// Returns true if passes, false otherwise.
// This test uses the interval timer to determine correct delay for
// the interval timer.
bool lockoutTimer_runTest() {
    //printf("Entered lockOut_runTest.\n");
	// keep running the test until BTN3 is pushed
    while(!(buttons_read() & BUTTONS_BTN3_MASK)){
        intervalTimer_init(1);
        intervalTimer_start(1);
        lockoutTimer_start();
		// stay in the loop until timer is done
        while (lockoutTimer_running());
        intervalTimer_stop(1);
        //printf("Interval Count is (%f).\n", intervalTimer_getTotalDurationInSeconds(1));
    }
    utils_msDelay(MS_DELAY);
    //printf("Exited lockOut_runTest.\n");
}
