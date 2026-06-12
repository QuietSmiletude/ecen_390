#include "transmitter.h"
#include "trigger.h"
#include "buttons.h"
#include "mio.h"
#include "utils.h"
#include "sound.h"
#include "autoReloadTimer.h"
#include <stdbool.h>
#include <stdio.h>

// The trigger state machine debounces both the press and release of gun
// trigger. Ultimately, it will activate the transmitter when a debounced press
// is detected.

#define AUTORELOAD_TIMER_EXPIRE_VALUE 300000
#define TRIGGER_TIMER_EXPIRE_VALUE 10000 // Defined in terms of 100 kHz ticks.
#define GUN_TRIGGER_PRESSED 1
#define TRIGGER_GUN_TRIGGER_MIO_PIN 10
#define MS_DELAY 300
#define GUN_RELOAD 11
#define FULL_CLIP 10

volatile static int32_t reloadCount;
volatile static int32_t debounceCount;
volatile static bool triggerEnable;
static bool ignoreGunInput;
trigger_shotsRemaining_t shotsRemaining;

volatile static bool reloaded;

// Trigger can be activated by either btn0 or the external gun that is attached to TRIGGER_GUN_TRIGGER_MIO_PIN
// Gun input is ignored if the gun-input is high when the init() function is invoked.
bool triggerPressed() {
	return ((!ignoreGunInput & (mio_readPin(TRIGGER_GUN_TRIGGER_MIO_PIN) == GUN_TRIGGER_PRESSED)) || 
                (buttons_read() & BUTTONS_BTN0_MASK));
}

// 4 states for the state machine
volatile static enum state_t {
  idle_st,
  press_debounce_st,
  wait_release_st,
  release_debouce_st
} current_state;

// Init trigger data-structures.
// Initializes the mio subsystem.
// Determines whether the trigger switch of the gun is connected
// (see discussion in lab web pages).
void trigger_init() {
  ignoreGunInput = false;
  mio_setPinAsInput(TRIGGER_GUN_TRIGGER_MIO_PIN);
  // If the trigger is pressed when trigger_init() is called, 
  // assume that the gun is not connected and ignore it.
  if (triggerPressed()) {
    ignoreGunInput = true;
  }
  shotsRemaining = GUN_RELOAD;
  reloaded = false;
}

// Standard tick function.
void trigger_tick() {

  // Perform state transition and update.
  switch(current_state) {
      case idle_st:
		// go to press_debounce_st if trigger is pressed and state machine is enabled
        if (triggerPressed() && triggerEnable) {
          reloadCount = 0;
          debounceCount = 0;
          current_state = press_debounce_st;
          reloaded = false;
        }
          break;
      case press_debounce_st:
		 // if the trigger is not pressed and debouce is not complete, return to idle_st
         if (!triggerPressed() && debounceCount < TRIGGER_TIMER_EXPIRE_VALUE) {
          current_state = idle_st; 
         }
		 // if the trigger is pressed and debouce is complete, go to wait_release_st
         else if (triggerPressed() && debounceCount >= TRIGGER_TIMER_EXPIRE_VALUE) {
          debounceCount = 0;
          transmitter_run(); //FIX ME after trigger_runtest()
          // play shooting sound if there are bullets left
           if (trigger_getRemainingShotCount() != 0) {
              sound_playSound(sound_gunFire_e);  //A laser-like sound is played each time a player fires a shot.
           }
           // otherwise play click sound
           else {
              sound_playSound(sound_gunClick_e); //If the clip is empty, a “click” sound is played when the trigger is pushed.
              //while(sound_isBusy());
           }
          
          current_state = wait_release_st; // FIXME: do we need to go to idle instead???? or release debounce??
         }
		 // if the trigger is pressed and debouce is not complete, remain in this state
         else if (triggerPressed() && debounceCount < TRIGGER_TIMER_EXPIRE_VALUE) {
          current_state = press_debounce_st;
         }
     // if no if conditions are met, print error message
         else {
          //printf("L\n");
         }
          break;
      case wait_release_st:
		// go to release_debouce_st once the trigger is released
        if (!triggerPressed()) {
          // shotsRemaining--;
          current_state = release_debouce_st;
        }
		// otherwise remain in this state
        else {
          // if it trigger has been held for 3 seconds, reload the clip
          if (reloadCount >= AUTORELOAD_TIMER_EXPIRE_VALUE && !reloaded) { // could be >=, but will cause infinite reload issue FIX ME
            sound_playSound(sound_gunReload_e);
            shotsRemaining = GUN_RELOAD;
            reloaded = true;
          }
          current_state = wait_release_st;
        }
          break;
      case release_debouce_st:
		// if the trigger is not pressed and debouce is complete, return to idle_st
        if (!triggerPressed() && debounceCount >= TRIGGER_TIMER_EXPIRE_VALUE) {
          //printf("U\n"); // FIX ME after trigger_runtest()
          if (!autoReloadTimer_running()) {
            shotsRemaining--;
          }
          
          current_state = idle_st; 
         }
		 // if the trigger is pressed and debouce is not complete, go to wait_release_st
         else if (triggerPressed() && debounceCount < TRIGGER_TIMER_EXPIRE_VALUE) {
          debounceCount = 0;
          current_state = wait_release_st;
         }
		 // if the trigger is not pressed and debouce is not complete, remain in this state
         else if (!triggerPressed() && debounceCount < TRIGGER_TIMER_EXPIRE_VALUE) {
          current_state = release_debouce_st;
         }
     // if no if conditions are met, print error message
         else {
          //printf("L\n");
         }
          break;
      default:
          // print an error message here?
          break;
  }
  
  // Perform state action.
  switch(current_state) {
      case idle_st:
        break;
      case press_debounce_st:
        debounceCount++;
        break;
      case wait_release_st:
        reloadCount++;
        break;
      case release_debouce_st:
        debounceCount++;
        break;
      default:
          // print an error message here?
          break;
  }  
}

// Enable the trigger state machine. The trigger state-machine is inactive until
// this function is called. This allows you to ignore the trigger when helpful
// (mostly useful for testing).
void trigger_enable() {
  triggerEnable = true;
}

// Disable the trigger state machine so that trigger presses are ignored.
void trigger_disable() {
  triggerEnable = false;
}

// Returns the number of remaining shots.
trigger_shotsRemaining_t trigger_getRemainingShotCount() {
  return shotsRemaining;
}

// Sets the number of remaining shots.
void trigger_setRemainingShotCount(trigger_shotsRemaining_t count) {
  shotsRemaining = count;
}

// Runs the test continuously until BTN3 is pressed.
// The test just prints out a 'D' when the trigger or BTN0
// is pressed, and a 'U' when the trigger or BTN0 is released.
// Depends on the interrupt handler to call tick function.
void trigger_runTest() {
  //printf("Entered trigger_runTest.\n");
	// keep running the test until BTN3 is pushed
  while (!(buttons_read() & BUTTONS_BTN3_MASK)) {
    trigger_enable();
  }
  utils_msDelay(MS_DELAY);
  //printf("Exited trigger_runTest.\n");
}
