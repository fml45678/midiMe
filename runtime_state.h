#ifndef RUNTIME_STATE_H
#define RUNTIME_STATE_H

#include <FastLED.h>
#include "config.h"

extern CRGB runtime_led_color_on;
extern CRGB runtime_led_color_off;

extern int runtime_button_notes[NUM_BUTTONS];
extern int runtime_pot_cc_numbers[NUM_POTS];
extern int runtime_pot_types[NUM_POTS];
extern bool runtime_pot_inverted[NUM_POTS];
extern int runtime_midi_channel;

#if BANK_ENABLED
extern bool bankingEnabled;
extern int bankButton;
extern int currentBank;
extern int bank_button_notes[NUM_BANKS][NUM_BUTTONS];
extern int bank_pot_cc_numbers[NUM_BANKS][NUM_POTS];
extern int bank_pot_types[NUM_BANKS][NUM_POTS];
extern bool bank_pot_inverted[NUM_BANKS][NUM_POTS];
#endif

void loadConfigFromEEPROM();
void saveConfigToEEPROM();

#endif
