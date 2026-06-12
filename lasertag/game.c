/*
This software is provided for student assignment use in the Department of
Electrical and Computer Engineering, Brigham Young University, Utah, USA.
Users agree to not re-host, or redistribute the software, in source or binary
form, to other persons or other institutions. Users may modify and use the
source code for personal or educational use.
For questions, contact Brad Hutchings or Jeff Goeders, https://ece.byu.edu/
*/

/*
The code in runningModes.c can be an example for implementing the game here.
*/

#include <stdio.h>

#include "hitLedTimer.h"
#include "interrupts.h"
#include "runningModes.h"
#include "trigger.h"
#include "switches.h"
#include "sound.h"
#include "detector.h"
#include "transmitter.h"
#include "trigger.h"
#include "mio.h"
#include "buttons.h"
#include "intervalTimer.h"
#include "detector.h"
#include "utils.h"
#include "lockoutTimer.h"
#include "histogram.h"
#include "autoReloadTimer.h"
#include "invincibilityTimer.h"
#include "mio.h"

#define INTERRUPTS_CURRENTLY_ENABLED true
#define FILTER_FREQUENCY_COUNT 10
#define TEAM_B_HIT_FREQUENCY 6
#define TEAM_A_HIT_FREQUENCY 9
#define PLAYER_LIVES 3
#define PLAYER_WOUNDS 5
#define MAGAZINE_SIZE 10
#define INVINCIBILITY_S_DELAY 5

#define GUN_TRIGGER_PRESSED 1
#define LAST_LIFE 1
#define TRIGGER_GUN_TRIGGER_MIO_PIN 10

#define ISR_CUMULATIVE_TIMER INTERVAL_TIMER_TIMER_0 // Used by the ISR.
#define TOTAL_RUNTIME_TIMER                                                    \
  INTERVAL_TIMER_TIMER_1 // Used to compute total run-time.
#define MAIN_CUMULATIVE_TIMER                                                  \
  INTERVAL_TIMER_TIMER_2 // Used to compute cumulative run-time in main.

static bool ignoredFrequencyArray[FILTER_FREQUENCY_COUNT];
static bool endgameLoop = true;

// This game supports two teams, Team-A and Team-B.
// Each team operates on its own configurable frequency.
// Each player has a fixed set of lives and once they
// have expended all lives, operation ceases and they are told
// to return to base to await the ultimate end of the game.
// The gun is clip-based and each clip contains a fixed number of shots
// that takes a short time to reload a new clip.
// The clips are automatically loaded.
// Runs until BTN3 is pressed.
void game_twoTeamTag(void) {

  runningModes_initAll();

  uint16_t lives = PLAYER_LIVES;
  sound_setVolume(sound_maximumVolume_e);

  // Configuration...
  //lives = PLAYER_LIVES;
  uint16_t hitCount = 0;
  // The gun has a “clip” that contains 10 shots.
  trigger_setRemainingShotCount(MAGAZINE_SIZE);

  // check if SW0 is high, if high, player is on team B  
  // shoots on 9, is hit on 6
  if (switches_read() & SWITCHES_SW0_MASK) {
    // cycles through player frequencies
    for (uint8_t i = 0; i < FILTER_FREQUENCY_COUNT; i++) {
      // set frequency 6 on
      if (i == TEAM_B_HIT_FREQUENCY) {
        ignoredFrequencyArray[i] = false;
      }
      // turn off all other frequencies
      else {
        ignoredFrequencyArray[i] = true;
      }
    }
    detector_setIgnoredFrequencies(ignoredFrequencyArray);
    transmitter_setFrequencyNumber(TEAM_A_HIT_FREQUENCY);
  }
  // if SW0 is low, player is on team A
  // shoots on 6, is hit on 9
  else {
    // cycles through player frequencies
    for (uint8_t i = 0; i < FILTER_FREQUENCY_COUNT; i++) {
      // set frequency 9 on
      if (i == TEAM_A_HIT_FREQUENCY) {
        ignoredFrequencyArray[i] = false;
      }
      // turn off all other frequencies
      else {
        ignoredFrequencyArray[i] = true;
      }
    }
    detector_setIgnoredFrequencies(ignoredFrequencyArray);
    transmitter_setFrequencyNumber(TEAM_B_HIT_FREQUENCY);
  }

  hitLedTimer_enable();   // lights up gun LED
  trigger_enable(); // Makes the state machine responsive to the trigger.
  
  // Printed info @ the end
  interrupts_enableTimerGlobalInts(); // Allow timer interrupts.
  interrupts_enableArmInts(); // ARM will now see interrupts after this.
  lockoutTimer_start(); // Ignore erroneous hits at startup (when all power
                        // values are essentially 0).
  
//A Gameboy startup sound will play when the lasertag kit is first turned on.
  sound_playSound(sound_gameStart_e);
  // wait till sound is done playing
  while(sound_isBusy()){
    lockoutTimer_start();
  }
  detector_clearHit();


  // Implement game loop...
  // Run until you detect BTN3 pressed or you ran out of lives
  while ((!(buttons_read() & BUTTONS_BTN3_MASK))) { // || (lives > 0)
    intervalTimer_start(MAIN_CUMULATIVE_TIMER); // Measure run-time when you are doing something.
                                                
    // Run filters, compute power, run hit-detection.
    detector(INTERRUPTS_CURRENTLY_ENABLED); // Interrupts are currently enabled.
    // check if a hit is detected
    if (detector_hitDetected()) {           // Hit detected
      hitCount++;                           // increment the hit count.
      detector_clearHit();                  // Clear the hit.
      detector_hitCount_t hitCounts[FILTER_FREQUENCY_COUNT]; // Store the hit-counts here.
      detector_getHitCounts(hitCounts);       // Get the current hit counts.
      histogram_plotUserHits(hitCounts);      // Plot the hit counts on the TFT.
      sound_playSound(sound_hit_e);         // An “ouch” sound is played each time a player is hit.
      
      // check if player has been hit 5 times, if so, decrement life
      if (hitCount == PLAYER_WOUNDS) {
        lives--;                              // decrememnt lives
        // if player runs out of lives, break from the while loop and proceed to 'game over'. Else, continue.
        if (lives == 0) break;
        sound_playSound(sound_loseLife_e);    // A “scream and die” sound is played when the player has lost a life.

        invincibilityTimer_start(INVINCIBILITY_S_DELAY);
        // invincible for 5 seconds
        while (invincibilityTimer_running());   

        hitCount = 0;
        lockoutTimer_start();
      }
    }

    // check if magazine is empty, reload if true
    if (trigger_getRemainingShotCount() == 0) {
      autoReloadTimer_start();
      // reload takes 3 seconds
      while (autoReloadTimer_running()) {
        mio_writePin(TRANSMITTER_OUTPUT_PIN, 0);
      }
      trigger_setRemainingShotCount(MAGAZINE_SIZE);   // reload magazine
    }
    intervalTimer_stop(MAIN_CUMULATIVE_TIMER); // All done with actual processing.
  }

  trigger_disable();        // Disable trigger. Dead people can't shoot.
  sound_playSound(sound_gameOver_e);    // A Pacman “game over” sound is played once a player has lost all lives.
  while (sound_isBusy());   // NEED to wait for sounds to finish, else will skip to final print screen

  // End game loop...
  // A voice will inform a player when they must drop from the game and “return to base.” 
  // This voice sound will be infinitely repeated, alternated with 1 second of silence.
  // uint16_t loop = 0;  // FIXME: delete this variable, set loop to always be true AFTER you figure out interrupts
  while(1){   //loop < 4
    // alternate 'return to base' with a second of silence
    if (endgameLoop){
      sound_playSound(sound_returnToBase_e);
      while (sound_isBusy());   // NEED to wait for sounds to finish, else will skip to final print screen
      endgameLoop = false;
    } else {
      sound_playSound(sound_oneSecondSilence_e);
      while (sound_isBusy());   // NEED to wait for sounds to finish, else will skip to final print screen
      endgameLoop = true;
    }
  }
  interrupts_disableArmInts(); // Done with game loop, disable the interrupts.
  hitLedTimer_turnLedOff();    // Save power :-)
}

