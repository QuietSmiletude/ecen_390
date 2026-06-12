#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "detector.h"
#include "mio.h"
#include "filter.h"
#include "interrupts.h"
#include "buffer.h"
#include "lockoutTimer.h"
#include "hitLedTimer.h"

#define NUM_FILTERS 10
#define DECIMATION_NUM 10
#define FIFTH 5
#define HALF 0.5
#define NEG -1
#define RESET 0
#define HALF_4095 4095/2
#define FUDGE 50
// test hit powers should make a hit on frequency 3 with fudge factor 5
static const uint16_t testHitPowers[NUM_FILTERS] = {32,58,24,257,12,41,26,76,6,45};
// test miss powers should not make a hit with fudge factor 
static const uint16_t testMissPowers[NUM_FILTERS] = {32,58,24,57,12,41,26,76,6,45};
static uint32_t testFudge = FIFTH;
static uint8_t powerValueIndices[NUM_FILTERS];
static double fudgeFactor = FUDGE;
static double threshold;
static bool frequencyArray[NUM_FILTERS];
static bool hitBool;
static bool ignoreHits;
static uint32_t hitCount[NUM_FILTERS];
static uint32_t invocationCount = 0;
static uint8_t playerThatCausedHit;
static double scaledAdcValue;
static double copiedPowerValues[10];

// Helper Functions
static void hit_detect();
static void swap(double* array, uint16_t index1, uint16_t index2);
// typedef uint16_t detector_hitCount_t;

// Initialize the detector module.
// By default, all frequencies are considered for hits.
// Assumes the filter module is initialized previously.
void detector_init() {
    // Re-init hitCount array to zeroes
    for (uint16_t i = 0; i < NUM_FILTERS; i++){
        hitCount[i] = 0;
    }
    ignoreHits = false;
    hitBool = false; // This could be uninitialized
}

// freqArray is indexed by frequency number. If an element is set to true,
// the frequency will be ignored. Multiple frequencies can be ignored.
// Your shot frequency (based on the switches) is a good choice to ignore.
void detector_setIgnoredFrequencies(bool freqArray[]) {
    // Copy freqArray into a global array to use in detector
    for (uint8_t i = 0; i < NUM_FILTERS; i++) {
        frequencyArray[i] = freqArray[i];
    }
    
}

// Runs the entire detector: decimating FIR-filter, IIR-filters,
// power-computation, hit-detection. If interruptsCurrentlyEnabled = true,
// interrupts are running. If interruptsCurrentlyEnabled = false you can pop
// values from the ADC buffer without disabling interrupts. If
// interruptsCurrentlyEnabled = true, do the following:
// 1. disable interrupts.
// 2. pop the value from the ADC buffer.
// 3. re-enable interrupts.
// Ignore hits on frequencies specified with detector_setIgnoredFrequencies().
// Assumption: draining the ADC buffer occurs faster than it can fill.
void detector(bool interruptsCurrentlyEnabled) { //check for hitDetect()**********
    invocationCount++;
    // Counts invocations of dectector for run time stats
    uint16_t elementCount = buffer_elements();
    static uint8_t everyTen = 0;
    uint32_t rawAdcValue; 
    double scaledAdcValue; 

    //add and filter elements from adc
    while (elementCount) {
        everyTen++;
    // 1. disable interrupts. 2. pop the value from the ADC buffer. 3. re-enable interrupts.
        if (interruptsCurrentlyEnabled) {
            interrupts_disableArmInts();
            rawAdcValue = buffer_pop();
            
            interrupts_enableArmInts();
        }
    //If interruptsCurrentlyEnabled = false,  pop values from the ADC buffer without disabling interrupts.
        else {
            rawAdcValue = buffer_pop();
        }

        /*
        Scale the integer value contained in rawAdcValue to a double that is between -1.0 and 1.0. 
        Store this value into a variable named scaledAdcValue. The ADC generates a 12-bit output that ranges from 0 to 4095.
        0 would map to -1.0. 4095 maps to 1.0.
        Values in between 0 and 4095 map linearly to values between -1.0 and 1.0. Note: this is a common source of bugs. Carefully test the code
        */
        if (rawAdcValue > HALF_4095) {
            scaledAdcValue = ((double)rawAdcValue - HALF_4095)/(HALF_4095);
        }
        else if (rawAdcValue < HALF_4095) {
            scaledAdcValue = ((double)rawAdcValue / HALF_4095) * NEG;
        }
        else {
            scaledAdcValue = RESET;
        }
        filter_addNewInput(scaledAdcValue);

    //filter every 10
        if (everyTen == DECIMATION_NUM) {
            filter_firFilter();
            for (uint8_t i = 0; i < NUM_FILTERS; i++) {
                filter_iirFilter(i);
                filter_computePower(i, false, false);
            }
/*if the lockoutTimer is not running, run the hit-detection algorithm. 
If you detect a hit and the frequency with maximum power is not an ignored frequency, do the following:
start the lockoutTimer.
start the hitLedTimer.
increment detector_hitArray at the index of the frequency of the IIR-filter output where you detected the hit. Note that detector_hitArray is a 10-element integer array that simply holds the current number of hits, for each frequency, that have occurred to this point.
set detector_hitDetectedFlag to true.
*/
        if (!lockoutTimer_running()) {
            hit_detect();
            //if a hit is detected
            if (detector_hitDetected()) {
                lockoutTimer_start();
                hitLedTimer_start();
                hitBool = true;
            }
        }
            
            everyTen = 0;
        }
        elementCount--;
    }
    
}
//copies the power values, sorts them, then sets the threshold
void hit_detect() {
    for (uint8_t i = 0; i < NUM_FILTERS; i++) {
        copiedPowerValues[i] = filter_getCurrentPowerValue(i);
    }
    uint8_t i,j; 
    /* advance the position through the entire array 
      (could do i < aLength-1 because single element is also min element) */
    for (i = 0; i < NUM_FILTERS-1; i++) {
        /* find the min element in the unsorted a[i .. aLength-1] */
        /* assume the min is the first element */
        int jMin = i;
        /* test against elements after i to find the smallest */
        for (j = i+1; j < NUM_FILTERS; j++) {
            /* if this element is less, then it is the new minimum */
            if (copiedPowerValues[j] < copiedPowerValues[jMin]) {
                /* found new minimum; remember its index */
                jMin = j;
            }
        }
        if (jMin != i) {
            swap(copiedPowerValues, i, jMin);
        }
    }
    threshold = copiedPowerValues[FIFTH] * fudgeFactor; //set the threshold  

    //check all 10 power values, see if there was a hit
    for (uint8_t i = 0; i < NUM_FILTERS; i++) {
        //if a power value is above the threshold, save which player that was, increment hitCount and return hit detected
        if (filter_getCurrentPowerValue(i) >= threshold) {
            // Ignore hits on frequencies specified with detector_setIgnoredFrequencies().
            if (frequencyArray[i]) { 
                hitBool = false;
                break;
            }
            //the player was hit
            else {
                playerThatCausedHit = i;
                hitBool = true;
                hitCount[i]++;
                break;
            }
        }
        else {
            hitBool = false;
        }
    }  
}

// Returns true if a hit was detected.
bool detector_hitDetected() {
    if (ignoreHits) {
        return false;
    }
    return hitBool;
}

// Returns the frequency number that caused the hit.
uint16_t detector_getFrequencyNumberOfLastHit() {
    if (detector_hitDetected()) {
        return playerThatCausedHit; 
    }
}

// Clear the detected hit once you have accounted for it.
void detector_clearHit() {
    hitBool = false;
}

// Ignore all hits. Used to provide some limited invincibility in some game
// modes. The detector will ignore all hits if the flag is true, otherwise will
// respond to hits normally.
void detector_ignoreAllHits(bool flagValue) {
    if (flagValue) {
        ignoreHits = true;
    }
    else {
        ignoreHits = false;
    }
}

// Get the current hit counts.
// Copy the current hit counts into the user-provided hitArray
// using a for-loop.
void detector_getHitCounts(detector_hitCount_t hitArray[]) {
    for(uint16_t i = 0; i < NUM_FILTERS; i++){
        hitArray[i] = hitCount[i];
    }
}

// Allows the fudge-factor index to be set externally from the detector.
// The actual values for fudge-factors is stored in an array found in detector.c  
void detector_setFudgeFactorIndex(uint32_t factor) {
    fudgeFactor = factor; //MILESTONE 4 TASK 1 (make an array of fudgefactors?)
}

// Returns the detector invocation count.
// The count is incremented each time detector is called.
// Used for run-time statistics.
uint32_t detector_getInvocationCount() {
    return invocationCount;
}

/******************************************************
******************** Test Routines ********************
******************************************************/

// Students implement this as part of Milestone 3, Task 3.
// Create two sets of power values and call your hit detection algorithm
// on each set. With the same fudge factor, your hit detect algorithm
// should detect a hit on the first set and not detect a hit on the second.
void detector_runTest() {
    printf("Starting detector_runTest\n");
    detector_init();
    /////////hit power values//////////
    for (uint16_t i = 0; i < NUM_FILTERS; i++){
        filter_setCurrentPowerValue(i, testHitPowers[i]);
    }
    printf("Current Power Values:\n");
    for(uint16_t i=0; i < NUM_FILTERS; i++){
        printf("%f ", filter_getCurrentPowerValue(i));
    }
    printf("\n");
    detector_setFudgeFactorIndex(testFudge);
    hit_detect();
    //if a hit was detected
    if(detector_hitDetected()){
        printf("Hit correctly detected\n");
        printf("Frequency number of hit: %d\n", detector_getFrequencyNumberOfLastHit());
        printf("Threshold: %f\n", threshold);
        printf("Sorted power values:\n");
        for(uint16_t i=0; i < NUM_FILTERS; i++){
            printf("%f ", copiedPowerValues[i]);
        }
        printf("\n");
    }
    //if a hit was not detected, print ERROR
    else{
        printf("ERROR No hit detected\n");
        printf("Threshold: %f\n", threshold);
        printf("Sorted power values:\n");
        for(uint16_t i=0; i < NUM_FILTERS; i++){
            printf("%f ", copiedPowerValues[i]);
        }
    }
    ////////no hit power values////////
    detector_init();
    for (uint16_t i = 0; i < NUM_FILTERS; i++){
        filter_setCurrentPowerValue(i, testMissPowers[i]);
    }
    printf("Current Power Values:\n");
    for(uint16_t i=0; i < NUM_FILTERS; i++){
        printf("%f ", filter_getCurrentPowerValue(i));
    }
    printf("\n");
    detector_setFudgeFactorIndex(testFudge);
    hit_detect();
    //if a hit wasn't deteced
    if(!detector_hitDetected()){
        printf("Hit correctly not detected\n");
        printf("Threshold: %f\n", threshold);
        printf("Sorted power values:\n");
        for(uint16_t i=0; i < NUM_FILTERS; i++){
            printf("%f ", copiedPowerValues[i]);
        }
    }
    //if a hit was detected, print an error
    else{
        printf("ERROR Hit detected\n");
        printf("Frequency number of hit: %d\n", detector_getFrequencyNumberOfLastHit());
        printf("Threshold: %f\n", threshold);
        printf("Sorted power values:\n");
        for(uint16_t i=0; i < NUM_FILTERS; i++){
            printf("%f ", copiedPowerValues[i]);
        }
        printf("\n");
    }
}
//swap two elements in an array
static void swap(double* array, uint16_t index1, uint16_t index2){
    double a = array[index1];
    array[index1] = array[index2];
    array[index2] = a;
}