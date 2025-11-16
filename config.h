/*
 * MIDI Controller Configuration
 * ============================
 * 
 * This file contains all the user-configurable settings for your MIDI controller.
 * Simply edit the values below to customize your controller's behavior.
 * 
 * After making changes, upload the code to your device.
 */

#ifndef CONFIG_H
#define CONFIG_H

// =============================================================================
// OTA (Over-The-Air) UPDATE CONFIGURATION
// =============================================================================

// Enable/disable OTA updates (true = enabled, false = disabled)
#define OTA_ENABLED true

// WiFi credentials for OTA updates
// Replace with your WiFi network name and password
#define WIFI_SSID "Fios-Qn7Md"
#define WIFI_PASSWORD "gage96seep43dun"

// OTA settings
#define OTA_HOSTNAME "MidiController"    // Device name that will appear on network
#define OTA_PASSWORD "midi2024"          // Password required for OTA updates (change this!)
#define OTA_PORT 3232                    // Port for OTA updates (default is fine)

// WiFi connection timeout in seconds
#define WIFI_TIMEOUT_SECONDS 30

// =============================================================================
// BASIC SETTINGS
// ============================================ =================================

// MIDI Channel (1-16)
// All buttons and potentiometers will use this channel
#define MIDI_CHANNEL 1

// Sleep timeout in minutes (device will sleep after this period of inactivity)
#define SLEEP_TIMEOUT_MINUTES 4

// =============================================================================
// BUTTON CONFIGURATION
// =============================================================================

// Number of buttons (don't change this unless you modify the hardware)
#define NUM_BUTTONS 1

// Button pin numbers (GPIO pins your buttons are connected to)
const int BUTTON_PINS[NUM_BUTTONS] = {
  10   // Button 1
};

// MIDI Notes for each button
// Use standard MIDI note numbers (0-127) or note names
// Common notes: C4=60, D4=62, E4=64, F4=65, G4=67, A4=69, B4=71, C5=72
const int BUTTON_NOTES[NUM_BUTTONS] = {
  60   // Button 1: C4
};

// =============================================================================
// POTENTIOMETER CONFIGURATION  
// =============================================================================

// Number of potentiometers
#define NUM_POTS 2

// Potentiometer pin numbers (analog pins)
const int POT_PINS[NUM_POTS] = {
  11,  // Pot 1
  12   // Pot 2
};

// MIDI CC (Control Change) numbers for each potentiometer
// Common CC numbers:
// 1 = Modulation, 7 = Volume, 10 = Pan, 11 = Expression
// 12-31 = General Purpose, 64 = Sustain, 65 = Portamento
const int POT_CC_NUMBERS[NUM_POTS] = {
  7,   // Pot 1: Channel Volume
  10   // Pot 2: Pan
};

// Potentiometer types: 0 = CC (Control Change), 1 = PB (Pitch Bend)
// Set to 1 for pitch bend, 0 for standard CC control
const int POT_TYPES[NUM_POTS] = {
  0,   // Pot 1: CC (Volume)
  0    // Pot 2: CC (Pan)
};

// Potentiometer inverted state (false = normal, true = inverted)
// Set to true to reverse the direction of a potentiometer
const bool POT_INVERTED[NUM_POTS] = {
  false,  // Pot 1: Not inverted
  false   // Pot 2: Not inverted
};

// =============================================================================
// LED CONFIGURATION
// =============================================================================

// Traditional LED configuration (non-addressable LEDs)
#define USE_TRADITIONAL_LEDS true
#define NUM_TRADITIONAL_LEDS 2

// Traditional LED pin numbers
const int LED_PINS[NUM_TRADITIONAL_LEDS] = {
  1,  // LED 1 (Bank 1 indicator or button activity)
  2   // LED 2 (Bank 2 indicator)
};

// LED strip settings (disabled when using traditional LEDs)
#define LED_DATA_PIN 48
#define NUM_LEDS 1  // Addressable LED on pin 48

// LED colors (for addressable LED or compatibility)
#define LED_COLOR_ON CRGB::Red      // Color when button is pressed
#define LED_COLOR_OFF CRGB::Black   // Color when button is released

// =============================================================================
// ADVANCED SETTINGS (usually don't need to change these)
// =============================================================================

// MIDI baud rate for serial MIDI
#define MIDI_BAUD_RATE MIDI_BAUD

// Sleep wake-up pins (buttons that can wake the device from sleep)
// Currently only button 1 (pin 10) can wake the device
#define WAKEUP_PIN_MASK (1ULL << 10)

// ========================================
// SERIAL MIDI CONFIGURATION
// ========================================
#define MIDI_BAUD_RATE 31250          // Standard MIDI baud rate

// Standard MIDI pins (ESP32-S3 compatible)
#define SERIAL_MIDI_TX 17   // GPIO17 for MIDI OUT
#define SERIAL_MIDI_RX 16   // GPIO16 for MIDI IN (if needed)

// ========================================
// WEB CONFIGURATION SERVER
// ========================================

// Enable/disable web configuration interface
#define WEB_CONFIG_ENABLED true

// Web server port (80 is standard for HTTP)
#define WEB_SERVER_PORT 80

// Web interface credentials (optional - leave blank for no password)
#define WEB_USERNAME "admin"      // Leave empty "" for no authentication
#define WEB_PASSWORD "midi123"    // Leave empty "" for no authentication

// ========================================
// BANK SWITCHING CONFIGURATION
// ========================================

// Enable/disable bank switching feature
#define BANK_ENABLED true

// Number of banks (2-8 recommended)
#define NUM_BANKS 2

// Bank button assignment (-1 = disabled, 0 = button index for single button)
// Set to the index of the button that will cycle through banks
// Example: 0 = Button 1 will be the bank button
// When set to -1, bank switching is disabled
#define BANK_BUTTON 0

// Bank change mode:
// 0 = Cycle through banks (press to go to next bank, wraps around)
// 1 = Toggle mode (press once for bank 2, press again for bank 1, etc.)
#define BANK_MODE 0

#endif // CONFIG_H
