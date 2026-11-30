#include <Arduino.h>  // C6: in PlatformIO-.cpp noetig
#include <Wire.h>     // C6: fuer Wire.begin(23, 22)
#include "pins.h"
#include "machine.h"
#include "encoder.h"
#include "menu.h"
#include "motion.h"
#include "loadcell.h"
#include "limitswitch.h"
#include "magencoder.h"

// Vocab:
// ISR: Interruption Service Routine
// IRAM_ATTR: store ISR function is fast memory


// TODO:
// Fix insert Probe State if else structure
// Fix Rotary Encode button bounce


// Program state
// ------------
// Owned by main.cpp (static = invisible to other files) and passed
// explicitly to the modules that need it.
static States      machineState = States::MENU;
static MenuState   ui;
static MachineData data;

//-----------------------------
//- Functions and Subroutines -
//-----------------------------

void testFinished(MachineData &d) {
  d.testComplete = true;
}

/// Setup and Super loop

void setup() {
  Serial.begin(115200);

  loadCellBegin();

  Wire.begin(I2C_SDA, I2C_SCL, 100000);  // C6: I2C-Pins explizit setzen
  menuBegin();

  if (!magEncoderBegin()) {  // after Wire.begin(): shares the I2C bus with the LCD
    Serial.println("AS5600 not found on I2C bus");
  } else if (!magEncoderMagnetOk()) {
    Serial.println("AS5600: magnet missing, too weak or too strong");
  }

  encoderBegin();

  limitSwitchBegin();  // before motionBegin(): homing needs the switch

  motionBegin(data.speed, data.acceleration);
  if (!motionHome()) {
    Serial.println("Homing failed: limit switch not found");  // motor stays disabled for moves
  } else {
    magEncoderReset();  // home = 0 for the magnetic encoder too
  }
}

void loop() {
  int counts;
  bool redraw;
  encoderRead(counts, redraw);

  int modulusMenuCounter = ((counts % 4) + 4) % 4;
  int modulusMenuCounterTwo = ((counts % 2) + 2) % 2;
  switch (machineState) {
    case States::MENU: {
        int menuItem = modulusMenuCounter;
        if (encoderButtonPressed()) {
          switch (menuItem) {
            case 0: {
                machineState = States::TEST;
                ui.activeSubMenu = menuItem;
                if (!data.probeReady) {
                  ui.menuDepth = 1;
                } else {
                  ui.menuDepth = 2;
                }
                break;
              }
            case 1: {
                machineState = States::INSERT_PROBE;
                ui.activeSubMenu = menuItem; // 1
                ui.menuDepth++;
		encoderReset();
                break;
              }
            case 2: {
                machineState = States::YOUNGS_MODULUS;
                ui.activeSubMenu = menuItem;
                ui.menuDepth++;
                break;
              }
            case 3: {
                machineState = States::INFO;
                ui.activeSubMenu = menuItem;
                ui.menuDepth++;
                break;
              }
          }
          ui.displayWrite = true;
          encoderClearButton();
        }
        break;
      }
    case States::TEST: {
        if ((!data.probeReady && encoderButtonPressed() && ui.menuDepth == 1) || ui.menuDepth == 3) {
          if (ui.menuDepth == 3) {
            delay(3000);
          }
          machineState = States::MENU;
          ui.activeSubMenu = -1;
          ui.menuDepth = 0;
          encoderReset();
          encoderClearButton();
          ui.displayWrite = true;
        } else if (ui.menuDepth == 2) {
          delay(3000);
          ui.menuDepth = 3;
          ui.displayWrite = true;
        }
        break;
      }
    case States::INSERT_PROBE: {
        if (redraw && ui.menuDepth == 1) {
          if (data.rodHeight + counts < 0) {
            data.rodHeight = 0;
          } else {
            data.rodHeight += counts;
          }
	  motionMoveToHeight(data.rodHeight);
          ui.displayWrite = true;
          encoderReset();
        }

        if (encoderButtonPressed() && ui.menuDepth < 3) {
          ui.menuDepth++;
          encoderReset();  // every page starts with a fresh counter
          ui.displayWrite = true;
        } else if (encoderButtonPressed() && ui.menuDepth == 3) {
          Serial.println("case");
          if (modulusMenuCounterTwo == 0) {
            data.probeReady = true;
          } else {
            data.probeReady = false;
          }
          machineState = States::MENU;
	  encoderReset();
          // rodHeight is kept: the motor stays where it is (specimen may be clamped)
          ui.activeSubMenu = -1;
          ui.menuDepth = 0;
          ui.displayWrite = true;
        }

        encoderClearButton();
        break;
      }
    case States::YOUNGS_MODULUS: {
        delay(6000);
        machineState = States::MENU;
        ui.activeSubMenu = -1;
        ui.menuDepth = 0;
        encoderReset();
        encoderClearButton();
        ui.displayWrite = true;
        break;
      }

    case States::INFO: {
        delay(6000);
        machineState = States::MENU;
        ui.activeSubMenu = -1;
        ui.menuDepth = 0;
        encoderReset();
        encoderClearButton();
        ui.displayWrite = true;
        break;
      }
    case States::HOMING: {

        break;
      }
  }
  // things need to be done every cycle after state machine
  // read the counter again: the state machine may have reset it
  counts = encoderCounts();
  modulusMenuCounter = ((counts % 4) + 4) % 4;
  modulusMenuCounterTwo = ((counts % 2) + 2) % 2;
  // draw lcd menu
  drawMenu(ui, data, modulusMenuCounter, modulusMenuCounterTwo, redraw);
  // run stepper
  motionRun();
}
