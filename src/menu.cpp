#include "menu.h"
#include "pins.h"
#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include <vector>

// Module-private: only menu.cpp talks to the LCD.
static LiquidCrystal_I2C lcd(I2C_ADDR, LCD_COLUMNS, LCD_LINES);

using UserInterface = std::vector<std::vector<std::vector<String>>>;
static const UserInterface menuItems = {
    {{"Start Test"},
     {"Insert Probe First,", "and Confirm!", "", ">Click to go back"},
     {"Force [N]:", "#FORCE", "Strain [mm]:", "#TRAVEL"},
     {"Test finished!", "Youngs Modulus:", "#YOUNGS_MODULUS",
      "Remove spec.+click"},
     {"Homing...", "Please wait", "", ""}}, // 0 -> main menucel specimen insert
    {{"Insert Probe"},
     {"Set Area [mm2]", "#AREA", "", "Press to continue"},
     {"Set Min Strain [%]", "#RANGE", "", "Press to continue"},
     {"Set Max Strain [%]", "#RANGE", "", "Press to continue"},
     {"Set Clamp Height [mm]", "#HEIGHT", "", "Press to continue"},
     {"Clamp Specimen", "", "", "Press To continue"},
     {"", "confirm insertion", "cancel insertion", ""}},
    {{"Youngs Modulus"}, {"Youngs Modulus:", "", "", ""}},
    {{"INFO"}, {"Status:", "Finished", "Error:", "None"}}};

void menuBegin() {
  lcd.init();
  lcd.backlight();
}

void drawMenu(MenuState &ui, const MachineData &data, int modulusMenuCounter,
              int modulusMenuCounterTwo, bool redraw) {
  if (!redraw && !ui.displayWrite) {
    return;
  }
  ui.displayWrite = false;

  const int activeSubMenu = ui.activeSubMenu;
  const int menuDepth = ui.menuDepth;

  lcd.clear();
  for (int i = 0; i <= 3; i++) {
    lcd.setCursor(1, i);
    switch (activeSubMenu) {
    case -1: { // CASE: Main Menu
      if (modulusMenuCounter == i) {
        lcd.print("> " + menuItems[i][0][0]);
      } else {
        lcd.print(menuItems[i][0][0]);
      }
      break;
    }
    case 0: { // CASE: Test
      switch (menuDepth) {
      case 1: { // PAGE 1
        lcd.print(menuItems[activeSubMenu][menuDepth][i]);
        break;
      }
      case 2: { // PAGE 2
        if (menuItems[activeSubMenu][menuDepth][i] == "#FORCE") {
          lcd.print(data.force);
        } else if (menuItems[activeSubMenu][menuDepth][i] == "#TRAVEL") {
          lcd.print(data.height, 2);

          // strain in % at the right end of the line, e.g. "(17.5%)"
          char pct[12];
          snprintf(pct, sizeof(pct), "(%.1f%%)", data.strain * 100.0f);
          lcd.setCursor(LCD_COLUMNS - strlen(pct), i);
          lcd.print(pct);
        } else {
          lcd.print(menuItems[activeSubMenu][menuDepth][i]);
        }
        break;
      }
      case 3: { // PAGE 3
        if (menuItems[activeSubMenu][menuDepth][i] == "#YOUNGS_MODULUS") {
          if (data.resultValid) {
            lcd.print(data.youngsModulus, 2);
            lcd.print(" MPa");
          } else {
            lcd.print("Invalid result");
          }

        } else {
          lcd.print(menuItems[activeSubMenu][menuDepth][i]);
        }

        break;
      }
      case 4: { // PAGE 4: homing (power-up and after the test)
        lcd.print(menuItems[activeSubMenu][menuDepth][i]);
        break;
      }
      }
      break;
    }
    case 1: { // CASE: Insert Probe
      switch (menuDepth) {
      case 1: { // PAGE 1: probe area
        if (menuItems[activeSubMenu][menuDepth][i] == "#AREA") {
          lcd.print(data.probeArea, 1);
        } else {
          lcd.print(menuItems[activeSubMenu][menuDepth][i]);
        }
        break;
      }
      case 2:   // PAGE 2: start of the strain range
      case 3: { // PAGE 3: end of the strain range
        if (menuItems[activeSubMenu][menuDepth][i] == "#RANGE") {
          // the value being set is in brackets, e.g. "[0.00] - 0.30"
          char range[20];
          snprintf(range, sizeof(range),
                   menuDepth == 2 ? "[%.2f] - %.2f" : "%.2f - [%.2f]",
                   data.strainMinPct / 100.0f, data.strainMaxPct / 100.0f);
          lcd.print(range);
        } else {
          lcd.print(menuItems[activeSubMenu][menuDepth][i]);
        }
        break;
      }
      case 4: { // PAGE 4: height
        if (menuItems[activeSubMenu][menuDepth][i] == "#HEIGHT") {
          lcd.print(data.rodHeight);
        } else {
          lcd.print(menuItems[activeSubMenu][menuDepth][i]);
        }
        break;
      }
      case 5: { // PAGE 5: clamp specimen
        lcd.print(menuItems[activeSubMenu][menuDepth][i]);
        break;
      }
      case 6: { // PAGE 6: confirm
        if ((modulusMenuCounterTwo + 1) == i) {
          lcd.print("> " + menuItems[activeSubMenu][menuDepth][i]);
        } else {
          lcd.print(menuItems[activeSubMenu][menuDepth][i]);
        }
        break;
      }
      }
      break;
    }
    case 2: { // CASE: Youngs Modulus

      if (i == 1) {

        if (data.resultValid) {
          lcd.print(data.youngsModulus, 2);
          lcd.print(" MPa");
        } else {
          lcd.print("No valid result");
        }

      } else {
        lcd.print(menuItems[activeSubMenu][menuDepth][i]);
      }

      break;
    }
    case 3: { // Case: INFO Page
      lcd.print(menuItems[activeSubMenu][menuDepth][i]);
      break;
    }
    }
  }
}
