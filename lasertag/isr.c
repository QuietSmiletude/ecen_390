#include "isr.h"
#include "lockoutTimer.h"
#include "autoReloadTimer.h"
#include "trigger.h"
#include "transmitter.h"
#include "hitLedTimer.h"
#include "interrupts.h"
#include "buffer.h"
#include "sound.h"
#include "invincibilityTimer.h"

// The interrupt service routine (ISR) is implemented here.
// Add function calls for state machine tick functions and
// other interrupt related modules.

// Perform initialization for interrupt and timing related modules.
void isr_init() {
    hitLedTimer_init();
    lockoutTimer_init();
    trigger_init();
    transmitter_init();
    buffer_init();
    sound_init();
    autoReloadTimer_init();
    invincibilityTimer_init();
}

// This function is invoked by the timer interrupt at 100 kHz.
void isr_function() {
    hitLedTimer_tick();
    lockoutTimer_tick();
    trigger_tick();
    transmitter_tick();
    // returns most recent ADC value at 100 kHz rate
    // and pass it to buffer_pushover
    buffer_pushover(interrupts_getAdcData()); 
    sound_tick();
    autoReloadTimer_tick();
    invincibilityTimer_tick();
}