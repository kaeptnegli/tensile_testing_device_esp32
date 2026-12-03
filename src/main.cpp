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


// Motor speeds in steps/s
static constexpr float TEST_SPEED   = 200.0f;  // TODO: test speed, slow
static constexpr float INSERT_SPEED = 800.0f;  // TODO: positioning while inserting the probe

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
  delay(1500);  // native USB: give the PC time to open the port, otherwise the first messages are lost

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
  Serial.println("Setup finished.");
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
		  Serial.println("Test started");
		  motionSetSpeed(TEST_SPEED);  // set speed before the move starts
		  motionMoveToHeight(0);
                }
                break;
              }
            case 1: {
                machineState = States::INSERT_PROBE;
		motionSetSpeed(INSERT_SPEED);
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
          // Test running: read force and rotation, print them to Serial.
          // Non-blocking so motionRun() keeps getting called in loop().
          magEncoderUpdate();  // must run every cycle, otherwise turns are lost
          if (loadCellUpdate()) {  // HX711 has a new value (10 or 80 Hz)
            data.force = loadCellGetForce();
          }
          data.turns  = magEncoderTurns();
          data.height = data.turns * LEAD_MM;

          // Serial output at a fixed rate, independent of the HX711
          static uint32_t lastPrintMs = 0;
          if (millis() - lastPrintMs >= 100) {
            lastPrintMs = millis();
            Serial.print(millis());
            Serial.print("\tF[N]: ");
            Serial.print(data.force, 3);
            Serial.print("\tturns: ");
            Serial.print(data.turns, 3);
            Serial.print("\th[mm]: ");
            Serial.println(data.height, 3);
          }

          // LCD refresh: drawMenu() only redraws when displayWrite is set.
          // Not every cycle: clearing and writing the LCD takes several ms.
          static uint32_t lastLcdMs = 0;
          if (millis() - lastLcdMs >= 250) {
            lastLcdMs = millis();
            ui.displayWrite = true;
          }

          // Button press ends the test
          if (limitSwitchPressed()) {
            encoderClearButton();
            ui.menuDepth = 3;
            ui.displayWrite = true;
          }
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
	  motionMoveToHeight(-1 * data.rodHeight);
          ui.displayWrite = true;
          encoderReset();
        }

        if (encoderButtonPressed() && ui.menuDepth < 3) {
          ui.menuDepth++;
          encoderReset();  // every page starts with a fresh counter
          ui.displayWrite = true;
        } else if (encoderButtonPressed() && ui.menuDepth == 3) {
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
