#include <Arduino.h>
#include <EEPROM.h>
#include "calibration.h"
#include "eeprom_map.h"
#include "midi_controls.h"

PotCalibration potCalibration[NUM_POTS];

static analog_t applyPotMappingDynamic(analog_t raw, const PotCalibration &cal) {
  if (raw <= cal.centerVal) {
    return map(raw, cal.minVal, cal.centerVal, 0, 512);
  }
  return map(raw, cal.centerVal, cal.maxVal, 512, 1023);
}

static analog_t applyPotMapping0(analog_t raw) { return applyPotMappingDynamic(raw, potCalibration[0]); }
static analog_t applyPotMapping1(analog_t raw) { return applyPotMappingDynamic(raw, potCalibration[1]); }
static analog_t applyPotMapping2(analog_t raw) { return applyPotMappingDynamic(raw, potCalibration[2]); }
static analog_t applyPotMapping3(analog_t raw) { return applyPotMappingDynamic(raw, potCalibration[3]); }
static analog_t applyPotMapping4(analog_t raw) { return applyPotMappingDynamic(raw, potCalibration[4]); }
static analog_t applyPotMapping5(analog_t raw) { return applyPotMappingDynamic(raw, potCalibration[5]); }

void loadPotCalibration() {
  for (int i = 0; i < NUM_POTS; i++) {
    EEPROM.get(POT_CALIBRATION_ADDR + i * sizeof(PotCalibration), potCalibration[i]);
    if (potCalibration[i].minVal < 0 || potCalibration[i].minVal > 4095 ||
        potCalibration[i].centerVal < 0 || potCalibration[i].centerVal > 4095 ||
        potCalibration[i].maxVal < 0 || potCalibration[i].maxVal > 4095 ||
        potCalibration[i].minVal >= potCalibration[i].centerVal ||
        potCalibration[i].centerVal >= potCalibration[i].maxVal) {
      potCalibration[i].minVal = 0;
      potCalibration[i].centerVal = 512;
      potCalibration[i].maxVal = 1023;
    }
  }
}

void savePotCalibration() {
  for (int i = 0; i < NUM_POTS; i++) {
    EEPROM.put(POT_CALIBRATION_ADDR + i * sizeof(PotCalibration), potCalibration[i]);
  }
  EEPROM.commit();
}

void applyPotCalibration() {
  static MappingFunction mapFuncs[] = {
    applyPotMapping0, applyPotMapping1, applyPotMapping2,
    applyPotMapping3, applyPotMapping4, applyPotMapping5
  };

  for (int i = 0; i < NUM_POTS && i < 6; i++) {
    if (ccPotentiometers[i] != nullptr) {
      ccPotentiometers[i]->map(mapFuncs[i]);
    }
    if (pbPotentiometers[i] != nullptr) {
      pbPotentiometers[i]->map(mapFuncs[i]);
    }
  }
}
