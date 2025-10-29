#include <Arduino.h>
#include <EEPROM.h>
#include "runtime_state.h"
#include "eeprom_map.h"

CRGB runtime_led_color_on = LED_COLOR_ON;
CRGB runtime_led_color_off = LED_COLOR_OFF;

int runtime_button_notes[NUM_BUTTONS];
int runtime_pot_cc_numbers[NUM_POTS];
int runtime_pot_types[NUM_POTS];
bool runtime_pot_inverted[NUM_POTS];
int runtime_midi_channel = MIDI_CHANNEL;

#if BANK_ENABLED
bool bankingEnabled = false;
int bankButton = BANK_BUTTON;
int currentBank = 0;
int bank_button_notes[NUM_BANKS][NUM_BUTTONS];
int bank_pot_cc_numbers[NUM_BANKS][NUM_POTS];
int bank_pot_types[NUM_BANKS][NUM_POTS];
bool bank_pot_inverted[NUM_BANKS][NUM_POTS];
#endif

void loadConfigFromEEPROM() {
  Serial.println("Loading configuration from EEPROM...");

  for (int i = 0; i < NUM_BUTTONS; i++) {
    EEPROM.get(BUTTON_NOTES_ADDR + i * sizeof(int), runtime_button_notes[i]);
    if (runtime_button_notes[i] < 0 || runtime_button_notes[i] > 127) {
      runtime_button_notes[i] = BUTTON_NOTES[i];
    }
  }

  for (int i = 0; i < NUM_POTS; i++) {
    EEPROM.get(POT_CC_ADDR + i * sizeof(int), runtime_pot_cc_numbers[i]);
    if (runtime_pot_cc_numbers[i] < 0 || runtime_pot_cc_numbers[i] > 127) {
      runtime_pot_cc_numbers[i] = POT_CC_NUMBERS[i];
    }
  }

  for (int i = 0; i < NUM_POTS; i++) {
    EEPROM.get(POT_TYPES_ADDR + i * sizeof(int), runtime_pot_types[i]);
    if (runtime_pot_types[i] < 0 || runtime_pot_types[i] > 1) {
      runtime_pot_types[i] = POT_TYPES[i];
    }
  }

  for (int i = 0; i < NUM_POTS; i++) {
    EEPROM.get(POT_INVERTED_ADDR + i * sizeof(bool), runtime_pot_inverted[i]);
  }

  EEPROM.get(MIDI_CHANNEL_ADDR, runtime_midi_channel);
  if (runtime_midi_channel < 1 || runtime_midi_channel > 16) {
    runtime_midi_channel = MIDI_CHANNEL;
  }

  uint32_t colorOn;
  uint32_t colorOff;
  EEPROM.get(LED_COLOR_ON_ADDR, colorOn);
  EEPROM.get(LED_COLOR_OFF_ADDR, colorOff);

  if (colorOn == 0 || colorOn == 0xFFFFFFFF) {
    runtime_led_color_on = LED_COLOR_ON;
  } else {
    runtime_led_color_on = CRGB(colorOn);
  }

  if (colorOff == 0xFFFFFFFF) {
    runtime_led_color_off = LED_COLOR_OFF;
  } else {
    runtime_led_color_off = CRGB(colorOff);
  }

#if BANK_ENABLED
  EEPROM.get(BANK_ENABLED_ADDR, bankingEnabled);
  EEPROM.get(BANK_BUTTON_ADDR, bankButton);
  EEPROM.get(CURRENT_BANK_ADDR, currentBank);

  if (bankButton < -1 || bankButton >= NUM_BUTTONS) {
    bankButton = BANK_BUTTON;
  }
  if (currentBank < 0 || currentBank >= NUM_BANKS) {
    currentBank = 0;
  }

  for (int bank = 0; bank < NUM_BANKS; bank++) {
    int bankOffset = BANK_DATA_ADDR + (bank * BANK_SIZE);

    for (int i = 0; i < NUM_BUTTONS; i++) {
      EEPROM.get(bankOffset + i * sizeof(int), bank_button_notes[bank][i]);
      if (bank_button_notes[bank][i] < 0 || bank_button_notes[bank][i] > 127) {
        bank_button_notes[bank][i] = BUTTON_NOTES[i];
      }
    }

    for (int i = 0; i < NUM_POTS; i++) {
      int offset = bankOffset + (NUM_BUTTONS * sizeof(int)) + (i * sizeof(int));
      EEPROM.get(offset, bank_pot_cc_numbers[bank][i]);
      if (bank_pot_cc_numbers[bank][i] < 0 || bank_pot_cc_numbers[bank][i] > 127) {
        bank_pot_cc_numbers[bank][i] = POT_CC_NUMBERS[i];
      }
    }

    for (int i = 0; i < NUM_POTS; i++) {
      int offset = bankOffset + (NUM_BUTTONS * sizeof(int)) + (NUM_POTS * sizeof(int)) + (i * sizeof(int));
      EEPROM.get(offset, bank_pot_types[bank][i]);
      if (bank_pot_types[bank][i] < 0 || bank_pot_types[bank][i] > 1) {
        bank_pot_types[bank][i] = POT_TYPES[i];
      }
    }

    for (int i = 0; i < NUM_POTS; i++) {
      int offset = bankOffset + (NUM_BUTTONS * sizeof(int)) + (NUM_POTS * sizeof(int) * 2) + (i * sizeof(bool));
      EEPROM.get(offset, bank_pot_inverted[bank][i]);
    }
  }

  Serial.print("Banking ");
  Serial.print(bankingEnabled ? "enabled" : "disabled");
  if (bankingEnabled && bankButton >= 0) {
    Serial.print(", bank button: ");
    Serial.print(bankButton + 1);
    Serial.print(", current bank: ");
    Serial.println(currentBank + 1);
  } else {
    Serial.println();
  }
#endif

  Serial.println("Configuration loaded from EEPROM");
}

void saveConfigToEEPROM() {
  Serial.println("Saving configuration to EEPROM...");

  for (int i = 0; i < NUM_BUTTONS; i++) {
    EEPROM.put(BUTTON_NOTES_ADDR + i * sizeof(int), runtime_button_notes[i]);
  }

  for (int i = 0; i < NUM_POTS; i++) {
    EEPROM.put(POT_CC_ADDR + i * sizeof(int), runtime_pot_cc_numbers[i]);
  }

  for (int i = 0; i < NUM_POTS; i++) {
    EEPROM.put(POT_TYPES_ADDR + i * sizeof(int), runtime_pot_types[i]);
  }

  for (int i = 0; i < NUM_POTS; i++) {
    EEPROM.put(POT_INVERTED_ADDR + i * sizeof(bool), runtime_pot_inverted[i]);
  }

  EEPROM.put(MIDI_CHANNEL_ADDR, runtime_midi_channel);
  EEPROM.put(LED_COLOR_ON_ADDR, runtime_led_color_on);
  EEPROM.put(LED_COLOR_OFF_ADDR, runtime_led_color_off);

#if BANK_ENABLED
  EEPROM.put(BANK_ENABLED_ADDR, bankingEnabled);
  EEPROM.put(BANK_BUTTON_ADDR, bankButton);
  EEPROM.put(CURRENT_BANK_ADDR, currentBank);

  for (int bank = 0; bank < NUM_BANKS; bank++) {
    int bankOffset = BANK_DATA_ADDR + (bank * BANK_SIZE);

    for (int i = 0; i < NUM_BUTTONS; i++) {
      EEPROM.put(bankOffset + i * sizeof(int), bank_button_notes[bank][i]);
    }

    for (int i = 0; i < NUM_POTS; i++) {
      int offset = bankOffset + (NUM_BUTTONS * sizeof(int)) + (i * sizeof(int));
      EEPROM.put(offset, bank_pot_cc_numbers[bank][i]);
    }

    for (int i = 0; i < NUM_POTS; i++) {
      int offset = bankOffset + (NUM_BUTTONS * sizeof(int)) + (NUM_POTS * sizeof(int)) + (i * sizeof(int));
      EEPROM.put(offset, bank_pot_types[bank][i]);
    }

    for (int i = 0; i < NUM_POTS; i++) {
      int offset = bankOffset + (NUM_BUTTONS * sizeof(int)) + (NUM_POTS * sizeof(int) * 2) + (i * sizeof(bool));
      EEPROM.put(offset, bank_pot_inverted[bank][i]);
    }
  }
#endif

  EEPROM.commit();
  Serial.println("Configuration saved to EEPROM");
}
