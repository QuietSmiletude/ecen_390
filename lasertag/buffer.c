#include "buffer.h"
#include "interrupts.h"

#define BUFFER_SIZE 32768
 
typedef struct {
    uint32_t indexIn; // Points to the next open slot.
    uint32_t indexOut; // Points to the next element to be removed.
    uint32_t elementCount; // Number of elements in the buffer.
    buffer_data_t data[BUFFER_SIZE]; // Values are stored here.
} buffer_t;
 
volatile static buffer_t buf;
 
 
// Initialize the buffer to empty.
void buffer_init(void) {
    buf.indexIn = 0;
    buf.indexOut = 0;
	buf.elementCount = 0;
}

 
// Add a value to the buffer. Overwrite the oldest value if full.
void buffer_pushover(buffer_data_t value) {
    // if queue is full, first do a pop
    if (buf.elementCount == BUFFER_SIZE) {
        buffer_pop();
    }
    // always push
    buf.data[buf.indexIn] = value;
    buf.elementCount++;
    // reset indexIn or increment it
    if (buf.indexIn == (BUFFER_SIZE - 1)) {
        buf.indexIn = 0;
    }
    else buf.indexIn++;
}
 
// Remove a value from the buffer. Return zero if empty.
buffer_data_t buffer_pop(void) {
    // return 0 if elementCount is 0
    if (buf.elementCount == 0) {
        return 0;
    }
    // otherwise perform pop
    else {
        buffer_data_t oldestBufferElement = buf.data[buf.indexOut];
        // reset indexOut 
        if (buf.indexOut == (BUFFER_SIZE - 1)) {
            buf.indexOut = 0;
        }
        // or increment it
        else {
            buf.indexOut++;
        }
        buf.elementCount--;
        return oldestBufferElement;
    }
}
 
// Return the number of elements in the buffer.
uint32_t buffer_elements(void) {
    return buf.elementCount;
}
 
// Return the capacity of the buffer in elements.
uint32_t buffer_size(void) {
    return BUFFER_SIZE;
}
