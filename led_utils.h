#ifndef LED_UTILS_H
#define LED_UTILS_H

#include <FastLED.h>
#include "config.h"

extern CRGB leds[NUM_LEDS > 0 ? NUM_LEDS : 1];

#endif
