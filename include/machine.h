#ifndef PM3_MACHINE_H
#define PM3_MACHINE_H

#include <stdint.h>

// State machine states
enum States {
  MENU,
  TEST,
  INSERT_PROBE,
  YOUNGS_MODULUS,
  INFO,
  HOMING
};

// Measured / machine values. Owned by main.cpp and passed by reference
// to whoever needs them (e.g. drawMenu), instead of being hidden globals.
struct MachineData {
  // Probe
  bool    probeReady    = false;
  float   probeArea     = 25.0f; // mm², set on the first Insert Probe page
  int     strainMinPct  = 0;     // %, evaluated strain range (0.00 - 0.30),
  int     strainMaxPct  = 30;    // %, set in Insert Probe; the test ends at max
  
  float youngsModulus = 0; // MPa
  bool resultValid = false;

  // Machine
  bool    testComplete  = false;
  int64_t rodHeight     = 0;
  float   force         = 0.0f;  // N, from the load cell
  float   turns         = 0.0f;  // spindle revolutions since homing (magencoder)
  float   height        = 0.0f;  // mm since homing: turns * LEAD_MM
  float   strain        = 0.0f;  // -, height / L0 (after preload)
  float   speed         = 800;
  float   acceleration  = 200;
};

#endif // PM3_MACHINE_H
