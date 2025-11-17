# EEPROM Configuration Persistence Fix

## Problem Summary

MIDI controller settings (button notes, pot CC numbers, pot types, inverted state, MIDI channel) were not persisting across boot cycles, even though WiFi credentials were saving correctly. This indicated EEPROM was working, but the configuration data was being overwritten or not loaded properly.

## Root Causes Identified

### 1. Bank Array Overwriting Runtime Values on Boot

**Location:** `midi_controls.cpp` in `initializeMIDIControls()` function

**Issue:** When banking was enabled, the `initializeMIDIControls()` function would overwrite the runtime configuration values (that were just loaded from EEPROM) with uninitialized bank array values.

**Execution Flow:**

1. `setup()` calls `loadConfigFromEEPROM()` → loads saved values into runtime arrays ✅
2. `setup()` calls `initializeMIDIControls()` → **overwrites** runtime values with bank arrays ❌
3. Bank arrays contained uninitialized data, so saved settings were lost

**Code Removed from `midi_controls.cpp`:**

```cpp
void initializeMIDIControls() {
  Serial.println("Initializing MIDI controls...");

#if WEB_CONFIG_ENABLED
#if BANK_ENABLED
  // ❌ DELETE THIS ENTIRE SECTION - IT OVERWRITES EEPROM VALUES
  if (bankingEnabled) {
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
  }
#endif
  // ❌ END OF SECTION TO DELETE

  // Continue with button/pot initialization...
  for (int i = 0; i < NUM_BUTTONS; i++) {
    buttons[i] = new NoteButton(
      BUTTON_PINS[i],
      {runtime_button_notes[i], Channel_1 + (runtime_midi_channel - 1)}
    );
    // ... rest of code
```

**Why This Fix Works:**

- The runtime values are already correctly loaded from EEPROM by `loadConfigFromEEPROM()`
- Bank switching should only update runtime values when the user explicitly switches banks via `switchToBank()`
- On boot, runtime values should reflect what's in EEPROM, not what's in the bank arrays
- Bank arrays are loaded from EEPROM in `loadConfigFromEEPROM()` and are already correct

### 2. Potentiometer Inverted State Defaulting to True

**Location:** `runtime_state.cpp` in `loadConfigFromEEPROM()` function

**Issue:** When EEPROM was uninitialized (factory fresh or after full erase), the `POT_INVERTED` addresses contained `0xFF` bytes. When read as a boolean, `0xFF` is interpreted as `true`, causing all potentiometers to be inverted by default.

**Solution Added:**

**In `config.h`:**

```cpp
// Potentiometer inverted state (false = normal, true = inverted)
// Set to true to reverse the direction of a potentiometer
const bool POT_INVERTED[NUM_POTS] = {
  false,  // Pot 1: Not inverted
  false   // Pot 2: Not inverted
};
```

**In `runtime_state.cpp`:**

```cpp
// BEFORE (No Validation):
for (int i = 0; i < NUM_POTS; i++) {
  EEPROM.get(POT_INVERTED_ADDR + i * sizeof(bool), runtime_pot_inverted[i]);
}

// AFTER (With Validation):
for (int i = 0; i < NUM_POTS; i++) {
  uint8_t invertedValue;
  EEPROM.get(POT_INVERTED_ADDR + i * sizeof(bool), invertedValue);
  // If EEPROM is uninitialized (0xFF) or invalid, use default
  if (invertedValue == 0xFF || invertedValue > 1) {
    runtime_pot_inverted[i] = POT_INVERTED[i];
  } else {
    runtime_pot_inverted[i] = (invertedValue != 0);
  }
}
```

**Why This Fix Works:**

- Checks if EEPROM value is `0xFF` (uninitialized) or invalid
- Falls back to the sensible default from `config.h` (not inverted)
- Once user saves settings, the proper boolean value is stored and used

## Additional Debug Enhancements Added

**In `runtime_state.cpp` `saveConfigToEEPROM()`:**

```cpp
void saveConfigToEEPROM() {
  Serial.println("Saving configuration to EEPROM...");

  // Debug output showing what's being saved
  Serial.print("  Button notes: ");
  for (int i = 0; i < NUM_BUTTONS; i++) {
    Serial.print(runtime_button_notes[i]);
    Serial.print(" ");
  }
  Serial.println();

  Serial.print("  Pot CC numbers: ");
  for (int i = 0; i < NUM_POTS; i++) {
    Serial.print(runtime_pot_cc_numbers[i]);
    Serial.print(" ");
  }
  Serial.println();

  Serial.print("  Pot types: ");
  for (int i = 0; i < NUM_POTS; i++) {
    Serial.print(runtime_pot_types[i]);
    Serial.print(" ");
  }
  Serial.println();

  Serial.print("  MIDI channel: ");
  Serial.println(runtime_midi_channel);

  // ... actual EEPROM.put() calls ...

  // Check if commit succeeded
  if (!EEPROM.commit()) {
    Serial.println("ERROR: EEPROM.commit() failed!");
  } else {
    Serial.println("Configuration saved to EEPROM successfully");
  }
}
```

**In `runtime_state.cpp` `loadConfigFromEEPROM()`:**

```cpp
void loadConfigFromEEPROM() {
  Serial.println("Loading configuration from EEPROM...");

  // ... EEPROM.get() calls ...

  // Debug output showing what was loaded
  Serial.print("  Loaded button notes: ");
  for (int i = 0; i < NUM_BUTTONS; i++) {
    Serial.print(runtime_button_notes[i]);
    Serial.print(" ");
  }
  Serial.println();

  Serial.print("  Loaded pot CC numbers: ");
  for (int i = 0; i < NUM_POTS; i++) {
    Serial.print(runtime_pot_cc_numbers[i]);
    Serial.print(" ");
  }
  Serial.println();

  Serial.print("  Loaded pot types: ");
  for (int i = 0; i < NUM_POTS; i++) {
    Serial.print(runtime_pot_types[i]);
    Serial.print(" ");
  }
  Serial.println();

  Serial.print("  Loaded MIDI channel: ");
  Serial.println(runtime_midi_channel);
}
```

## How to Apply This Fix to Other Codebases

### Step 1: Check for Bank Array Overwrites

Look in your `initializeMIDIControls()` or equivalent initialization function for code that looks like:

```cpp
if (bankingEnabled) {
  runtime_button_notes[i] = bank_button_notes[currentBank][i];
  runtime_pot_cc_numbers[i] = bank_pot_cc_numbers[currentBank][i];
  runtime_pot_types[i] = bank_pot_types[currentBank][i];
  runtime_pot_inverted[i] = bank_pot_inverted[currentBank][i];
}
```

**Delete this entire section** from the initialization function. It should NOT run on boot.

### Step 2: Add POT_INVERTED Default

In your `config.h`:

```cpp
const bool POT_INVERTED[NUM_POTS] = {
  false,  // Pot 1
  false,  // Pot 2
  // ... etc for all pots
};
```

### Step 3: Add EEPROM Validation for Booleans

In your `loadConfigFromEEPROM()` function, replace direct boolean reads with validated reads:

```cpp
// Replace this:
EEPROM.get(POT_INVERTED_ADDR + i * sizeof(bool), runtime_pot_inverted[i]);

// With this:
uint8_t invertedValue;
EEPROM.get(POT_INVERTED_ADDR + i * sizeof(bool), invertedValue);
if (invertedValue == 0xFF || invertedValue > 1) {
  runtime_pot_inverted[i] = POT_INVERTED[i];
} else {
  runtime_pot_inverted[i] = (invertedValue != 0);
}
```

### Step 4: Add Debug Output (Optional but Recommended)

Add Serial.print statements in both save and load functions to see what values are being written/read.

### Step 5: Verify EEPROM.commit() Success

```cpp
if (!EEPROM.commit()) {
  Serial.println("ERROR: EEPROM.commit() failed!");
} else {
  Serial.println("Configuration saved successfully");
}
```

## Files Modified in This Fix

1. `midi_controls.cpp` - Removed bank array overwrite code from `initializeMIDIControls()`
2. `config.h` - Added `POT_INVERTED[]` default array
3. `runtime_state.cpp` - Added validation for boolean EEPROM reads and debug output

## Testing Procedure

1. Upload code with fixes
2. Configure settings via web interface
3. Watch Serial Monitor for "Configuration saved successfully" message
4. Reboot device
5. Watch Serial Monitor for loaded values
6. Verify settings are correct in web interface
7. Verify MIDI behavior matches configured settings

## Why WiFi Credentials Worked But MIDI Config Didn't

- WiFi credentials are only loaded once during boot in `loadWiFiCredentials()`
- They are never overwritten by initialization code
- MIDI config was being overwritten by the bank array code in `initializeMIDIControls()`
- This explains why EEPROM appeared to work for WiFi but not MIDI settings
