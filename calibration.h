#ifndef CALIBRATION_H
#define CALIBRATION_H

#include <Control_Surface.h>
#include "config.h"

struct PotCalibration {
  int minVal;
  int centerVal;
  int maxVal;
};

extern PotCalibration potCalibration[NUM_POTS];

void loadPotCalibration();
void savePotCalibration();
void applyPotCalibration();

#endif
