#include <Arduino.h>
#include <Wire.h>
#include "AS5600.h"
#include "magencoder.h"

static AS5600  sensor(&Wire);
static bool    connected = false;
static int32_t position  = 0;   // last read multi-turn position in counts

bool magEncoderBegin() {
  sensor.begin();                           // no pin: software direction, DIR must be on GND
  sensor.setDirection(AS5600_CLOCK_WISE);   // swap to AS5600_COUNTERCLOCK_WISE to invert
  connected = sensor.isConnected();
  if (connected) {
    magEncoderReset();
  }
  return connected;
}

bool magEncoderConnected() {
  return connected;
}

void magEncoderUpdate() {
  if (!connected) {
    return;
  }
  position = sensor.getCumulativePosition();
}

int32_t magEncoderPosition() {
  return position;
}

float magEncoderTurns() {
  return (float)position / MAGENC_COUNTS_PER_TURN;
}

void magEncoderReset() {
  if (!connected) {
    return;
  }
  sensor.resetCumulativePosition(0);
  position = 0;
}

bool magEncoderMagnetOk() {
  if (!connected) {
    return false;
  }
  return sensor.magnetDetected() && !sensor.magnetTooWeak() && !sensor.magnetTooStrong();
}
