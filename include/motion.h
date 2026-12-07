#ifndef PM3_MOTION_H
#define PM3_MOTION_H

// Stepper motor module. The AccelStepper object lives privately in motion.cpp.

// Spindle lead: mm of travel per spindle revolution.
// Public so other modules (e.g. the magnetic encoder on the spindle) can convert turns to mm.
constexpr float LEAD_MM = 1.75f;  // TODO: check your spindle lead

// Configure the driver. Call once in setup().
void motionBegin(float speed, float acceleration);

// Change the maximum speed (steps/s) for the following moves.
// Can be called while moving: the stepper accelerates/brakes to the new speed.
void motionSetSpeed(float speed);

// Blocking: drive to the limit switch, back off, set home = 0.
// Needs limitSwitchBegin() first. Returns false if the switch was not
// found within the maximum homing distance.
bool motionHome();

// true after a successful motionHome().
bool motionIsHomed();

// Move to a height above home (in counter units). Ignored until homed.
void motionMoveToHeight(long relPosition);

// Non-blocking: call every loop() cycle while the motor should move.
// Stops the motor if it would drive further into the limit switch.
void motionRun();

// Test functions
void motionStop();
void motionInvalidateHome();
void motionStartTest();
bool motionMoving();

#endif // PM3_MOTION_H
