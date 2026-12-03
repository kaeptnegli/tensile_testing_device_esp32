#include <Arduino.h>
#include "HX711.h"
#include "loadcell.h"
#include "pins.h"

static HX711 loadCell;

// Last measured force in Newton
static float loadCellForce = 0.0f;

// Calibration factor in counts per kg
static const float CALIBRATION_FACTOR = 65499.4239f;

// Gravitational acceleration in m/s^2
static const float GRAVITY = 9.81f;

void loadCellBegin() {
  //loadCell.begin(DOUT_PIN, SCK_PIN);
  loadCell.begin(DOUT_PIN, SCK_PIN); //Übergabe der Pins

  //loadCell.set_scale(420.0);   // Kalibrierfaktor, selbst bestimmen evt. mit Programm
  loadCell.set_scale(CALIBRATION_FACTOR);
  
  //loadCell.tare();
  loadCell.tare(); // Misst den aktuellen Rohwert und speichert ihn als Offset.
  // Der Offset wird dan bei der Kalibrierten Messung abgezogen. 
  // Achtung: beim einsetzen von tare muss die Loadcell noch nicht belasatet werden. 

}

// Read and store a new force measurement
bool loadCellUpdate() {
    if (loadCell.is_ready()) {

        float mass = loadCell.get_units(1);

        loadCellForce = mass * GRAVITY;

        return true;
    }

    return false;
}

// Return the last measured force in Newton
float loadCellGetForce() {
    return loadCellForce;
}
