#ifndef PM3_MAGENCODER_H
#define PM3_MAGENCODER_H

#include <stdint.h>

// Magnetic angle encoder module (AS5600, I2C address 0x36).
// Shares the I2C bus with the LCD. The sensor object lives privately in
// magencoder.cpp. Wiring: VCC 3V3, GND, SDA/SCL like the LCD, DIR to GND
// (counting direction is set in software).

// 4096 counts per revolution (12 bit).
constexpr int32_t MAGENC_COUNTS_PER_TURN = 4096;

// Initialise the sensor. Wire.begin() must have been called before.
// Returns false if the sensor does not answer on the I2C bus.
bool magEncoderBegin();

// true if the sensor answered in magEncoderBegin().
bool magEncoderConnected();

// Read the sensor and update the multi-turn position.
// Call every loop(): at least 3 times per revolution, otherwise turns are lost.
void magEncoderUpdate();

// Position since the last reset, in counts (4096 per turn, can be negative).
int32_t magEncoderPosition();

// Same position in revolutions.
float magEncoderTurns();

// Set the current position to 0 (e.g. after homing).
void magEncoderReset();

// true if a magnet is detected and its field is neither too weak nor too strong.
bool magEncoderMagnetOk();

#endif // PM3_MAGENCODER_H
