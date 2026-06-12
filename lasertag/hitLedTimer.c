#include "hitLedTimer.h"
#include "leds.h"
#include "mio.h"
#include "buttons.h"
#include "utils.h"
#include <stdio.h>
#include <stdbool.h>

// The hitLedTimer is active for 1/2 second once it is started.
// While active, it turns on the LED connected to MIO pin 11
// and also LED LD0 on the ZYBO board.

#define MS_DELAY 300
#define TURN_ON 1 
#define TURN_OFF 0

volatile static bool hitStart;
volatile static bool hitEnable;
volatile static int32_t count;

// 2 states for the state machine
volatile static enum state_t {
    idle_st,
    run_st
} current_state;

// Need to init things.
void hitLedTimer_init() {
    hitStart = true;
    mio_setPinAsOutput(HIT_LED_TIMER_OUTPUT_PIN);
    current_state = idle_st;
}

// Standard tick function.
void hitLedTimer_tick() {

    // Perform state transition and update.
    switch(current_state) {
        case idle_st:
			// go to run_st only when timer has started and is enabled
            if (hitStart && hitEnable) {
                hitLedTimer_turnLedOn();
                count = HIT_LED_TIMER_EXPIRE_VALUE - 1;
                current_state = run_st;
            }
            break;
        case run_st:
			// turn off the led after 500 ms and return to idle_st
            if (count <= 0) {
                hitLedTimer_turnLedOff();
                hitStart = false;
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
void hitLedTimer_start() {
    hitStart = true;
}

// Returns true if the timer is currently running.
bool hitLedTimer_running() {
    return hitStart;
}

// Turns the gun's hit-LED on.
void hitLedTimer_turnLedOn() {
    // Turn on LD0, above switch 0
    leds_write(TURN_ON);
    // Turn on LED1, which is connected to JF-3.
    mio_writePin(HIT_LED_TIMER_OUTPUT_PIN, TURN_ON);
}

// Turns the gun's hit-LED off.
void hitLedTimer_turnLedOff() {
    // Turn off LD0, above switch 0
    leds_write(TURN_OFF);
    // Turn off LED1, which is connected to JF-3.
    mio_writePin(HIT_LED_TIMER_OUTPUT_PIN, TURN_OFF);
}

// Disables the hitLedTimer.
void hitLedTimer_disable() {
    hitEnable = false;
}

// Enables the hitLedTimer.
void hitLedTimer_enable() {
    hitEnable = true;
}

// Runs a visual test of the hit LED until BTN3 is pressed.
// The test continuously blinks the hit-led on and off.
// Depends on the interrupt handler to call tick function.
void hitLedTimer_runTest() {
    //printf("Entered hitLED_runTest.\n");
	// keep running the test until BTN3 is pushed
    while ((!(buttons_read() & BUTTONS_BTN3_MASK))) {
        hitLedTimer_enable();
        hitLedTimer_start();
		// stay in the loop until timer is done
        while (hitLedTimer_running());     
        utils_msDelay(MS_DELAY);
    }
    utils_msDelay(MS_DELAY);
    //printf("Exited hitLED_runTest.\n");
}
