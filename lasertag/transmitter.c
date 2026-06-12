#include "buttons.h"
#include "transmitter.h"
#include "mio.h"
#include "switches.h"
#include "filter.h"
#include "utils.h"
#include <stdio.h>
#include <stdbool.h>

// The transmitter state machine generates a square wave output at the chosen
// frequency as set by transmitter_setFrequencyNumber(). The step counts for the
// frequencies are provided in filter.h

#define TRANSMITTER_HIGH_VALUE 1
#define TRANSMITTER_LOW_VALUE 0
#define MS_DELAY 300
#define DUTY_CYCLE 2
#define CONTINUOUS_MS 200

volatile static bool transmitterRunning;
volatile static bool continuousMode;
volatile static uint16_t playerNumber;
volatile static int32_t generationCount;
volatile static int32_t tickCount;
volatile static int32_t frequencyTick;

// helper function to set output pin high
void transmitter_set_jf1_to_one() {
  mio_writePin(TRANSMITTER_OUTPUT_PIN, TRANSMITTER_HIGH_VALUE); // Write a '1' to JF-1.
}

// helper function to set output pin low
void transmitter_set_jf1_to_zero() {
  mio_writePin(TRANSMITTER_OUTPUT_PIN, TRANSMITTER_LOW_VALUE); // Write a '0' to JF-1.
}

// 3 states for the state machine
volatile static enum state_t {
  idle_st,
  wave_up_st,
  wave_down_st,
  done_st
} current_state;

// Standard init function.
void transmitter_init() {
  mio_setPinAsOutput(TRANSMITTER_OUTPUT_PIN);  // Configure the signal direction of the pin to be an output.
  transmitterRunning = false;
  continuousMode = false;
}

// Standard tick function.
void transmitter_tick() {
  // Perform state transition and update.
    switch(current_state) {
        case idle_st:
		  // go to wave_up_st if transmitterRunning is true
          if (transmitterRunning) {
            generationCount = 0;
            tickCount = 0;
            frequencyTick = filter_frequencyTickTable[playerNumber] / DUTY_CYCLE;
            transmitter_set_jf1_to_one();
            current_state = wave_up_st;
          }
      // stay in idle_st until transmitterRunning is true
          else {
            current_state = idle_st;
          } 
            break;
        case wave_up_st:
		  // remain in this state if both counter are not done yet
          if ((generationCount < TRANSMITTER_PULSE_WIDTH) && tickCount < frequencyTick) {
            current_state = wave_up_st;
          }
		  // go to wave_down_st if tickCount is done but 200 ms is not done
          else if ((generationCount < TRANSMITTER_PULSE_WIDTH) && tickCount >= frequencyTick) {
            tickCount = 0;
            transmitter_set_jf1_to_zero();
            current_state = wave_down_st;
          }
		  // 200 ms is up, return to idle_st
          else if (generationCount >= TRANSMITTER_PULSE_WIDTH) {
            current_state = done_st;
          }
            break;
        case wave_down_st:
		  // remain in this state if both counter are not done yet
          if ((generationCount < TRANSMITTER_PULSE_WIDTH) && tickCount < frequencyTick) {
            current_state = wave_down_st;
          }
		  // go to wave_up_st if tickCount is done but 200 ms is not done
          else if ((generationCount < TRANSMITTER_PULSE_WIDTH) && tickCount >= frequencyTick) {
            tickCount = 0;
            transmitter_set_jf1_to_one();
            current_state = wave_up_st;
          }
		  // 200 ms is up, return to idle_st
          else if (generationCount >= TRANSMITTER_PULSE_WIDTH) {
            current_state = done_st;
          }
            break;
        case done_st:
          if (continuousMode) {
            generationCount = 0;
            tickCount = 0;
            frequencyTick = filter_frequencyTickTable[playerNumber] / DUTY_CYCLE;
            transmitter_set_jf1_to_one();
            current_state = wave_up_st;
          }
          else {
            transmitter_set_jf1_to_zero();
            transmitterRunning = false;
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
        case wave_up_st:
          generationCount++;
          tickCount++;
            break;
        case wave_down_st:
          generationCount++;
          tickCount++;
            break;
        case done_st:
          break;
        default:
            // print an error message here.
            break;
    }  
}

// Activate the transmitter.
void transmitter_run() {
  transmitterRunning = true;
}

// Returns true if the transmitter is still running.
bool transmitter_running() {
  return transmitterRunning;
}

// Sets the frequency number. If this function is called while the
// transmitter is running, the frequency will not be updated until the
// transmitter stops and transmitter_run() is called again.
void transmitter_setFrequencyNumber(uint16_t frequencyNumber) {
  playerNumber = frequencyNumber;
}

// Returns the current frequency setting.
uint16_t transmitter_getFrequencyNumber() {
  return playerNumber;
}

// Runs the transmitter continuously.
// if continuousModeFlag == true, transmitter runs continuously, otherwise, it
// transmits one burst and stops. To set continuous mode, you must invoke
// this function prior to calling transmitter_run(). If the transmitter is
// currently in continuous mode, it will stop running if this function is
// invoked with continuousModeFlag == false. It can stop immediately or wait
// until a 200 ms burst is complete. NOTE: while running continuously,
// the transmitter will only change frequencies in between 200 ms bursts.
void transmitter_setContinuousMode(bool continuousModeFlag) {
  continuousMode = continuousModeFlag;
}

/******************************************************************************
***** Test Functions
******************************************************************************/

// Prints out the clock waveform to stdio. Terminates when BTN3 is pressed.
// Does not use interrupts, but calls the tick function in a loop.

/* example code below */ // NOT USED //
// Prints out the clock waveform to stdio. Terminates when BTN1 is pressed.
// Prints out one line of 1s and 0s that represent one period of the clock signal, in terms of ticks.
#define TRANSMITTER_TEST_TICK_PERIOD_IN_MS 10
#define BOUNCE_DELAY 5
void transmitter_runTest() {
  //printf("starting transmitter_runTest()\n");
	// keep running the test until BTN3 is pushed
  while (!(buttons_read() & BUTTONS_BTN1_MASK)) {         // Run continuously until BTN1 is pressed.
    uint16_t switchValue = switches_read() % FILTER_FREQUENCY_COUNT;  // Compute a safe number from the switches.
    transmitter_setFrequencyNumber(switchValue);          // set the frequency number based upon switch value.
    transmitter_run();                                    // Start the transmitter.
	// stay in the loop until timer is done
	while (transmitter_running()) {                       // Keep ticking until it is done.
      transmitter_tick();                                 // tick.
      utils_msDelay(TRANSMITTER_TEST_TICK_PERIOD_IN_MS);  // short delay between ticks.
    }
    //printf("completed one test period.\n");
  }
  do {utils_msDelay(BOUNCE_DELAY);} while (buttons_read());
  //printf("exiting transmitter_runTest()\n");
}
/* example code above */ // NOT USED //

// Tests the transmitter in non-continuous mode.
// The test runs until BTN3 is pressed.
// To perform the test, connect the oscilloscope probe
// to the transmitter and ground probes on the development board
// prior to running this test. You should see about a 300 ms dead
// spot between 200 ms pulses.
// Should change frequency in response to the slide switches.
// Depends on the interrupt handler to call tick function.
void transmitter_runTestNoncontinuous() {
  //printf("Entered transmitter_runTestNoncontinuous.\n");
	// keep running the test until BTN3 is pushed
  while (!(buttons_read() & BUTTONS_BTN3_MASK)) {
    transmitter_run();
    uint16_t switchValue = switches_read() % FILTER_FREQUENCY_COUNT;
    transmitter_setFrequencyNumber(switchValue); 
	// stay in the loop until timer is done
    while (transmitter_running());
    utils_msDelay(MS_DELAY);
  }
  utils_msDelay(MS_DELAY);
  //printf("Exited transmitter_runTestNoncontinuous.\n");
}

// Tests the transmitter in continuous mode.
// To perform the test, connect the oscilloscope probe
// to the transmitter and ground probes on the development board
// prior to running this test.
// Transmitter should continuously generate the proper waveform
// at the transmitter-probe pin and change frequencies
// in response to changes in the slide switches.
// Test runs until BTN3 is pressed.
// Depends on the interrupt handler to call tick function.
void transmitter_runTestContinuous() {
  //printf("Entered transmitter_runTestContinuous.\n");
	// keep running the test until BTN3 is pushed
  transmitter_setContinuousMode(true);
  transmitter_run();
  while (!(buttons_read() & BUTTONS_BTN3_MASK)) {
    uint16_t switchValue = switches_read() % FILTER_FREQUENCY_COUNT;
    transmitter_setFrequencyNumber(switchValue);  
    utils_msDelay(5);        
	// // stay in the loop until timer is done
  //   while (transmitter_running());
  }
  utils_msDelay(MS_DELAY);
  //printf("Exited transmitter_runTestContinuous.\n");
}

