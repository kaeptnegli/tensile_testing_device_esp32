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

#include "evaluation.h"
#include <cmath>

// Vocab:
// ISR: Interruption Service Routine
// IRAM_ATTR: store ISR function is fast memory


// TODO:
// Fix insert Probe State if else structure
// Fix Rotary Encode button bounce

// Parameter
static constexpr float PROBE_AREA_STEP = 0.5f; // mm² per encoder click (default area: machine.h)
static constexpr float JAW_OFFSET = 117;
static constexpr float KM = 1.0f;
static constexpr float F_PRELOAD = 5;
static constexpr float F_MAX = 500;
static constexpr int STRAIN_LIMIT_PCT = 100; // highest selectable strain (default range: machine.h)

static constexpr float ENCODER_PULL_SIGN = -1;
static constexpr unsigned long TIMEOUT = 120000;
#if CONFIG_IDF_TARGET_ESP32
// Classic ESP32: static DRAM is limited (~124 KB), 12000 samples (144 KB) don't fit
static constexpr int CAPACITY = 8000;
#else
static constexpr int CAPACITY = 12000;
#endif

// Measurement data
static Sample samples[CAPACITY];

static int n = 0;
static bool preloaded = false;

static float F0 = 0;
static float turns0 = 0;
static float L0 = 0;

static unsigned long started = 0;
static unsigned long lastForce = 0;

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

static void finishTest(bool normal) {

    motionStop();
    motionInvalidateHome();

    data.resultValid =
        normal && preloaded &&
        evaluate(
            samples,
            n,
            L0,
            data.probeArea,
            KM,
            data.youngsModulus
        );

    data.testComplete = true;
    data.probeReady = false;

    ui.menuDepth = 3;
    ui.displayWrite = true;
}

// Back to the state after power-up (home again), so a new test can be run.
// The last result (youngsModulus, resultValid) is kept.
static void resetMachine() {

    motionSetSpeed(data.speed);
    if (!motionHome()) {
        Serial.println("Homing failed: limit switch not found");
    } else {
        magEncoderReset();
    }

    data.rodHeight = 0;
    data.height = 0;
    data.probeReady = false;
    data.testComplete = false;

    Serial.println("Machine reset.");
}

/// Setup and Super loop

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
  // Native USB: without an open serial monitor every print would block up to
  // 2 s (UI and motor freeze). 0 = never wait, drop data nobody reads.
  Serial.setTxTimeoutMs(0);
#endif
  delay(1500);  // native USB: give the PC time to open the port, otherwise the first messages are lost

  loadCellBegin();

  Wire.begin(I2C_SDA, I2C_SCL, 100000);  // C6: I2C-Pins explizit setzen
  menuBegin();

  // Show the homing page now: setup() blocks until homing is done
  ui.activeSubMenu = 0;
  ui.menuDepth = 4;
  drawMenu(ui, data, 0, 0, true);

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

  // Homing page -> main menu, ignore encoder input made while homing
  ui.activeSubMenu = -1;
  ui.menuDepth = 0;
  ui.displayWrite = true;
  encoderReset();
  encoderClearButton();

  Serial.println("Setup finished.");
}

void loop() {

  magEncoderUpdate();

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
                
                Serial.println("--- Test Start Check ---");

                Serial.print("Probe ready: ");
                Serial.println(data.probeReady);

                Serial.print("Homed: ");
                Serial.println(motionIsHomed());

                Serial.print("Magnet OK: ");
                Serial.println(magEncoderMagnetOk());

                Serial.print("PROBE_AREA: ");
                Serial.println(data.probeArea);

                Serial.print("JAW_OFFSET: ");
                Serial.println(JAW_OFFSET);

                Serial.print("F_MAX: ");
                Serial.println(F_MAX);

                Serial.print("KM: ");
                Serial.println(KM);
                
		Serial.print("LO: ");
                Serial.println(L0);

                if (!data.probeReady
                    || !motionIsHomed()
                    || !magEncoderMagnetOk()
                    || data.probeArea <= 0
                    || JAW_OFFSET <= 0
                    || F_MAX <= F_PRELOAD
                    || KM <= 0) {

                    ui.menuDepth = 1;

                } else {

                    ui.menuDepth = 2;

                    n = 0;
                    preloaded = false;
                    data.strain = 0;

                    data.resultValid = false;
                    data.testComplete = false;

                    started = millis();
                    lastForce = millis();

                    Serial.println("Test started");

                    motionSetSpeed(TEST_SPEED);
                    motionStartTest();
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

        if (ui.menuDepth == 1) {
            // Start check failed ("Insert Probe First"): click -> back to menu
            if (encoderButtonPressed()) {
                machineState = States::MENU;
                ui.activeSubMenu = -1;
                ui.menuDepth = 0;
                encoderReset();
                encoderClearButton();
                ui.displayWrite = true;
            }

        } else if (ui.menuDepth == 2) {
            // Test running
            const float strainMin = data.strainMinPct / 100.0f;
            const float strainMax = data.strainMaxPct / 100.0f;

            if (limitSwitchPressed() || data.strain > strainMax) {
                // Normal test end
                finishTest(true);

            } else if (encoderButtonPressed()) {
                // Emergency stop
                //|| !motionMoving()
                //|| millis() - started >= TIMEOUT
                //|| millis() - lastForce > 500
                encoderClearButton();
                finishTest(false);
                Serial.println("Not Aus!");

            } else if (loadCellUpdate()) {
                // New measurement
                lastForce = millis();

                data.force = loadCellGetForce();
                data.turns = magEncoderTurns();

                if (!std::isfinite(data.force)
                    || fabs(data.force) >= F_MAX
                    || !magEncoderMagnetOk()) {
                    // Force and sensor limits
                    finishTest(false);
                    Serial.println("Force limits");

                } else {

                    // Preload
                    if (!preloaded && data.force >= F_PRELOAD) {

                        F0 = data.force;
                        turns0 = data.turns;

                        L0 = JAW_OFFSET
                           + ENCODER_PULL_SIGN
                           * turns0 * LEAD_MM;

                        if (L0 <= 0) { // cannot happen
                            finishTest(false);
                            Serial.println("negative length");
                        } else {
                            preloaded = true;
                        }
                    }

                    // Store measurement (only after a valid preload)
                    if (preloaded) {

                        data.height =
                            ENCODER_PULL_SIGN // not necessary
                            * (data.turns - turns0)
                            * LEAD_MM;

                        data.strain = data.height / L0;

                        if (data.strain >= strainMin && data.strain <= strainMax) {

                            if (n >= CAPACITY) {
                                finishTest(false);
                                Serial.println("Capacity");
                            } else {
                                Serial.print("HEIGHT: ");
                                Serial.println(data.height);

                                Serial.print("STRAIN: ");
                                Serial.println(data.strain);

                                Serial.print("Force: ");
                                Serial.println(data.force);

                                samples[n++] = {
                                    millis() - started,
                                    data.force,
                                    data.height
                                };
                            }
                        }
                    }
                }
            }

            // LCD refresh while the test runs
            static uint32_t lastLcdMs = 0;

            if (millis() - lastLcdMs >= 250) {
                lastLcdMs = millis();
                ui.displayWrite = true;
            }

        } else if (ui.menuDepth == 3) {
            // Result page: click -> homing page (drawn at the end of this loop pass)
            if (encoderButtonPressed()) {
                encoderClearButton();
                ui.menuDepth = 4;
                ui.displayWrite = true;
            }

        } else if (ui.menuDepth == 4) {
            // Homing page is on the LCD: reset the machine, then back to menu
            resetMachine();  // blocks while homing

            machineState = States::MENU;
            ui.activeSubMenu = -1;
            ui.menuDepth = 0;
            encoderReset();
            encoderClearButton();
            ui.displayWrite = true;
        }

        break;
    }
    case States::INSERT_PROBE: {
        // Page 1: set probe area
        if (redraw && ui.menuDepth == 1) {
          data.probeArea += counts * PROBE_AREA_STEP;
          if (data.probeArea < PROBE_AREA_STEP) {
            data.probeArea = PROBE_AREA_STEP;
          }
          ui.displayWrite = true;
          encoderReset();
        }

        // Page 2: set start of the strain range (pushes the end up if needed)
        if (redraw && ui.menuDepth == 2) {
          data.strainMinPct = constrain(data.strainMinPct + counts, 0, STRAIN_LIMIT_PCT - 1);
          if (data.strainMaxPct <= data.strainMinPct) {
            data.strainMaxPct = data.strainMinPct + 1;
          }
          ui.displayWrite = true;
          encoderReset();
        }

        // Page 3: set end of the strain range (always above the start)
        if (redraw && ui.menuDepth == 3) {
          data.strainMaxPct = constrain(data.strainMaxPct + counts, data.strainMinPct + 1, STRAIN_LIMIT_PCT);
          ui.displayWrite = true;
          encoderReset();
        }

        // Page 4: set height
        if (redraw && ui.menuDepth == 4) {
          if (data.rodHeight + counts < 0) {
            data.rodHeight = 0;
          } else {
            data.rodHeight += counts;
          }
	  motionMoveToHeight(-1 * data.rodHeight);
          ui.displayWrite = true;
          encoderReset();
        }

        if (encoderButtonPressed() && ui.menuDepth < 6) {
          ui.menuDepth++;
          encoderReset();  // every page starts with a fresh counter
          ui.displayWrite = true;
        } else if (encoderButtonPressed() && ui.menuDepth == 6) {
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
