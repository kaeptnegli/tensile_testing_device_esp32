#ifndef PM3_LOADCELL_H
#define PM3_LOADCELL_H

// Load cell module. The HX711 object lives privately in loadcell.cpp.

// Configure and tare the load cell. Call once in setup().
void loadCellBegin();

// Update the force measurement.
// Return true if a new measurement is available.
bool loadCellUpdate();

// Return the last measured force in Newton.
float loadCellGetForce();

#endif // PM3_LOADCELL_H
