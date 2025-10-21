# MIDI Controller Configuration Guide

## Quick Start

To customize your MIDI controller, simply edit the `config.h` file and upload the code to your device. No need to touch the main code!

## What You Can Configure

### 🎹 Button MIDI Notes

Change which MIDI notes your buttons send by editing the `BUTTON_NOTES` array in `config.h`:

```cpp
const int BUTTON_NOTES[NUM_BUTTONS] = {
  60,  // Button 1: C4
  62,  // Button 2: D4
  64,  // Button 3: E4
  // ... add more notes
};
```

**Common MIDI Note Numbers:**

- C4 = 60 (Middle C)
- C#4 = 61
- D4 = 62
- D#4 = 63
- E4 = 64
- F4 = 65
- F#4 = 66
- G4 = 67
- G#4 = 68
- A4 = 69
- A#4 = 70
- B4 = 71
- C5 = 72

### 🎛️ Potentiometer CC Numbers

Change which MIDI Control Change messages your potentiometers send:

```cpp
const int POT_CC_NUMBERS[NUM_POTS] = {
  7,   // Pot 1: Volume
  10,  // Pot 2: Pan
  1,   // Pot 3: Modulation
  // ... add more CC numbers
};
```

**Common MIDI CC Numbers:**

- 1 = Modulation Wheel
- 7 = Channel Volume
- 10 = Pan
- 11 = Expression
- 64 = Sustain Pedal
- 65 = Portamento On/Off
- 12-31 = General Purpose Controllers

### ⚙️ Basic Settings

- **MIDI Channel**: Change `MIDI_CHANNEL` (1-16)
- **Sleep Timeout**: Change `SLEEP_TIMEOUT_MINUTES`
- **LED Colors**: Modify `LED_COLOR_ON` and `LED_COLOR_OFF`

## Hardware Pin Configuration

If you need to change which pins your buttons and potentiometers are connected to:

```cpp
// Button pins (digital GPIO)
const int BUTTON_PINS[NUM_BUTTONS] = {
  7, 8, 9, 10, 11, 12, 13
};

// Potentiometer pins (analog)
const int POT_PINS[NUM_POTS] = {
  1, 2, 3, 4, 5, 6
};
```

## How to Upload Changes

### Method 1: USB Cable (Traditional)

1. Edit `config.h` with your desired settings
2. Save the file
3. Upload the code to your ESP32 using Arduino IDE
4. Your controller now uses the new settings!

### Method 2: OTA Update (Wireless) ✨

1. Edit `config.h` with your WiFi credentials:
   ```cpp
   #define WIFI_SSID "Your_WiFi_Name"
   #define WIFI_PASSWORD "Your_WiFi_Password"
   ```
2. Upload once via USB to enable OTA
3. For future updates: Use Arduino IDE's "Tools > Port" and select your device's IP address
4. Upload wirelessly!

## 📡 OTA (Over-The-Air) Updates

Your MIDI controller supports wireless firmware updates! Here's how:

### Setup OTA (One-time)

1. **Configure WiFi**: Edit these lines in `config.h`:

   ```cpp
   #define WIFI_SSID "YOUR_WIFI_NETWORK"
   #define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
   #define OTA_PASSWORD "midi2024"  // Change this password!
   ```

2. **Upload via USB**: Upload the firmware once using a USB cable

3. **Check Connection**: The LEDs will show connection status:
   - **Blue blinking**: Connecting to WiFi
   - **Green**: WiFi connected successfully
   - **Red**: WiFi connection failed

### Using OTA Updates

1. **Find Your Device**: In Arduino IDE, go to Tools > Port
2. **Select Network Port**: You'll see "MidiController at [IP_ADDRESS]"
3. **Upload Wirelessly**: Just click Upload - no USB cable needed!

### OTA Status LEDs

- **Purple**: OTA update in progress
- **Purple (varying brightness)**: Update progress
- **White**: Update completed successfully
- **Red**: Update failed

### OTA Security

- Change `OTA_PASSWORD` in config.h for security
- Only devices on your WiFi network can update the firmware
- The default password is `midi2024` - **change this!**

### Disable OTA

Set `OTA_ENABLED false` in config.h if you don't want wireless updates.

## Reintroducing Sleep (Optional)

If you want to bring back power-saving after stabilizing USB, reintroduce it in controlled stages:

1. **Manual Trigger First** – Expose a `sleepRequested` flag tied to a long-press or utility button and call a lean `enterDeepSleep()` helper; skip automatic timers until USB tests pass.
2. **Keep LEDs Quiet** – In that helper, avoid FastLED work (just blank the strip once) so the sleep sequence is fast and predictable before calling `esp_light_sleep_start()` or `esp_deep_sleep_start()`.
3. **Quiesce MIDI** – Stop Control Surface pipes and flush USB Serial right before sleep so the host sees a clean disconnect.
4. **Simple Wake Path** – Enable GPIO wake on the main button only, then use a dedicated `handleWake()` to reinitialize USB, Control Surface, and optional WiFi in the same order as a cold boot.
5. **Guarded Build** – Wrap all sleep logic in `#if ENABLE_SLEEP_TESTS` so you can flip back to an always-awake firmware quickly if USB regressions reappear.

## Troubleshooting

- **Controller not responding**: Check that pin numbers match your wiring
- **Wrong MIDI channel**: Verify `MIDI_CHANNEL` setting
- **LEDs not working**: Check `LED_DATA_PIN` and `NUM_LEDS` settings
- **Sleep issues**: Adjust `WAKEUP_PIN_MASK` if needed
- **WiFi won't connect**: Check SSID/password, ensure 2.4GHz network
- **OTA not showing in Arduino IDE**: Ensure device and computer are on same network
- **OTA update fails**: Check OTA password, try restarting device

## Need More Buttons or Pots?

If you add more hardware:

1. Increase `NUM_BUTTONS` or `NUM_POTS`
2. Add the new pin numbers to the arrays
3. Add the corresponding MIDI notes/CC numbers

The code will automatically handle the additional controls!
