#include <Arduino.h>
#include "runtime_state.h"
#include "midi_controls.h"
#include "config.h"

// =============================================================================
// POTENTIOMETER CALIBRATION CONSTANTS
// =============================================================================

// Potentiometer calibration (14-bit resolution: 0-16383)
// Adjust these values to eliminate dead zones at the ends of travel
// Turn pot fully left to find minimum, fully right to find maximum
constexpr analog_t POT_MAX_RAW_VALUE = 16383;  // 2^14 - 1
constexpr analog_t POT_MIN_VALUE = 300;  // About 256
constexpr analog_t POT_MAX_VALUE = 14500;  // About 16127

// =============================================================================
// POTENTIOMETER MAPPING FUNCTION
// =============================================================================

// Maps raw potentiometer values to eliminate dead zones
analog_t potMappingFunction(analog_t raw) {
  raw = constrain(raw, POT_MIN_VALUE, POT_MAX_VALUE);
  return map(raw, POT_MIN_VALUE, POT_MAX_VALUE, 0, POT_MAX_RAW_VALUE);
}

// =============================================================================
// CONTROL SURFACE OBJECTS
// =============================================================================

USBMIDI_Interface midi;
BluetoothMIDI_Interface bmidi;
HardwareSerialMIDI_Interface serialmidi{Serial1, MIDI_BAUD_RATE};
BidirectionalMIDI_PipeFactory<3> pipes;

NoteButton* buttons[NUM_BUTTONS] = {};
CCPotentiometer* ccPotentiometers[NUM_POTS] = {};
PBPotentiometer* pbPotentiometers[NUM_POTS] = {};

#if BANK_ENABLED && WEB_CONFIG_ENABLED
static unsigned long lastBankChange = 0;
static constexpr unsigned long BANK_DEBOUNCE = 300;
#endif

void initializeMIDIControls() {
  Serial.println("Initializing MIDI controls...");

#if WEB_CONFIG_ENABLED
// #if BANK_ENABLED
//   if (bankingEnabled) {
//     for (int i = 0; i < NUM_BUTTONS; i++) {
//       if (i != bankButton) {
//         runtime_button_notes[i] = bank_button_notes[currentBank][i];
//       }
//     }
//     for (int i = 0; i < NUM_POTS; i++) {
//       runtime_pot_cc_numbers[i] = bank_pot_cc_numbers[currentBank][i];
//       runtime_pot_types[i] = bank_pot_types[currentBank][i];
//       runtime_pot_inverted[i] = bank_pot_inverted[currentBank][i];
//     }
//   }
// #endif

  for (int i = 0; i < NUM_BUTTONS; i++) {
    buttons[i] = new NoteButton(
      BUTTON_PINS[i],
      {runtime_button_notes[i], Channel_1 + (runtime_midi_channel - 1)}
    );
#if BANK_ENABLED
    // If this button is the bank button, set velocity to 0 (no MIDI output)
    if (bankingEnabled && i == bankButton) {
      buttons[i]->setVelocity(0);
    }
#endif
  }

  for (int i = 0; i < NUM_POTS; i++) {
    if (runtime_pot_types[i] == 0) {
      ccPotentiometers[i] = new CCPotentiometer(
        POT_PINS[i],
        {runtime_pot_cc_numbers[i], Channel_1 + (runtime_midi_channel - 1)}
      );
      ccPotentiometers[i]->map(potMappingFunction);
      if (runtime_pot_inverted[i]) {
        ccPotentiometers[i]->invert();
      }
      pbPotentiometers[i] = nullptr;
    } else {
      pbPotentiometers[i] = new PBPotentiometer(
        POT_PINS[i],
        Channel_1 + (runtime_midi_channel - 1)
      );
      pbPotentiometers[i]->map(potMappingFunction);
      if (runtime_pot_inverted[i]) {
        pbPotentiometers[i]->invert();
      }
      ccPotentiometers[i] = nullptr;
    }
  }
#else
  for (int i = 0; i < NUM_BUTTONS; i++) {
    buttons[i] = new NoteButton(
      BUTTON_PINS[i],
      {BUTTON_NOTES[i], Channel_1 + (MIDI_CHANNEL - 1)}
    );
  }

  for (int i = 0; i < NUM_POTS; i++) {
    if (POT_TYPES[i] == 0) {
      ccPotentiometers[i] = new CCPotentiometer(
        POT_PINS[i],
        {POT_CC_NUMBERS[i], Channel_1 + (MIDI_CHANNEL - 1)}
      );
      ccPotentiometers[i]->map(potMappingFunction);
      pbPotentiometers[i] = nullptr;
    } else {
      pbPotentiometers[i] = new PBPotentiometer(
        POT_PINS[i],
        Channel_1 + (MIDI_CHANNEL - 1)
      );
      pbPotentiometers[i]->map(potMappingFunction);
      ccPotentiometers[i] = nullptr;
    }
  }
#endif

  Serial.println("MIDI controls initialized successfully!");
}

void reinitializeMIDIControls() {
#if WEB_CONFIG_ENABLED
  Serial.println("Reinitializing MIDI controls with new settings...");

  for (int i = 0; i < NUM_BUTTONS; i++) {
    delete buttons[i];
    buttons[i] = nullptr;
  }

  for (int i = 0; i < NUM_POTS; i++) {
    delete ccPotentiometers[i];
    ccPotentiometers[i] = nullptr;
    delete pbPotentiometers[i];
    pbPotentiometers[i] = nullptr;
  }

  for (int i = 0; i < NUM_BUTTONS; i++) {
    buttons[i] = new NoteButton(
      BUTTON_PINS[i],
      {runtime_button_notes[i], Channel_1 + (runtime_midi_channel - 1)}
    );
#if BANK_ENABLED
    // If this button is the bank button, set velocity to 0 (no MIDI output)
    if (bankingEnabled && i == bankButton) {
      buttons[i]->setVelocity(0);
    }
#endif
  }

  for (int i = 0; i < NUM_POTS; i++) {
    if (runtime_pot_types[i] == 0) {
      ccPotentiometers[i] = new CCPotentiometer(
        POT_PINS[i],
        {runtime_pot_cc_numbers[i], Channel_1 + (runtime_midi_channel - 1)}
      );
      ccPotentiometers[i]->map(potMappingFunction);
      if (runtime_pot_inverted[i]) {
        ccPotentiometers[i]->invert();
      }
      pbPotentiometers[i] = nullptr;
    } else {
      pbPotentiometers[i] = new PBPotentiometer(
        POT_PINS[i],
        Channel_1 + (runtime_midi_channel - 1)
      );
      pbPotentiometers[i]->map(potMappingFunction);
      if (runtime_pot_inverted[i]) {
        pbPotentiometers[i]->invert();
      }
      ccPotentiometers[i] = nullptr;
    }
  }

  Serial.println("MIDI controls reinitialized with new settings!");
#else
  Serial.println("Web configuration disabled; reinitialize skipped.");
#endif
}

#if BANK_ENABLED && WEB_CONFIG_ENABLED
void switchToBank(int newBank) {
  if (newBank < 0 || newBank >= NUM_BANKS || newBank == currentBank) {
    return;
  }

  Serial.print("Switching from bank ");
  Serial.print(currentBank + 1);
  Serial.print(" to bank ");
  Serial.println(newBank + 1);

  currentBank = newBank;

  for (int i = 0; i < NUM_BUTTONS; i++) {
    if (i != bankButton) {
      runtime_button_notes[i] = bank_button_notes[currentBank][i];
    }
  }

  for (int i = 0; i < NUM_POTS; i++) {
    runtime_pot_cc_numbers[i] = bank_pot_cc_numbers[currentBank][i];
    runtime_pot_types[i] = bank_pot_types[currentBank][i];
    runtime_pot_inverted[i] = bank_pot_inverted[currentBank][i];
  }

  reinitializeMIDIControls();
}

void checkBankSwitch() {
  if (!bankingEnabled || bankButton < 0 || bankButton >= NUM_BUTTONS) {
    return;
  }

  if (buttons[bankButton] == nullptr) {
    return;
  }

  if (buttons[bankButton]->getButtonState() == Button::Falling) {
    unsigned long now = millis();
    if (now - lastBankChange > BANK_DEBOUNCE) {
      lastBankChange = now;
      int nextBank = (currentBank + 1) % NUM_BANKS;
      switchToBank(nextBank);
    }
  }
}
#endif
