/**
 * MIDI Controller with User-Configurable Settings and OTA Updates
 * Originally written by PieterP, 2019-08-07
 * https://github.com/tttapa/Control-Surface
 *
 * Configuration lives in config.h; this sketch orchestrates the
 * higher-level subsystems that were split into dedicated modules.
 */

#include <FastLED.h>
#include <EEPROM.h>
#include <Control_Surface.h>
#include "config.h"
#include "eeprom_map.h"
#include "led_utils.h"
#include "runtime_state.h"
#include "midi_controls.h"
#include "wifi_manager.h"
#if WEB_CONFIG_ENABLED
#include "web_config.h"
#endif

namespace {
#if NUM_LEDS > 0
constexpr uint8_t kLedBrightness = 128;
#endif
constexpr unsigned long kSerialBaud = 115200;
}

void setup() {
  Serial.begin(kSerialBaud);
  delay(150);
  Serial.println();
  Serial.println(F("Booting MIDI controller..."));

  Control_Surface | pipes | bmidi;
  Control_Surface | pipes | midi;
  Control_Surface | pipes | serialmidi;

#if USE_TRADITIONAL_LEDS
  for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
    pinMode(LED_PINS[i], OUTPUT);
    digitalWrite(LED_PINS[i], LOW);
  }
#endif

#if NUM_LEDS > 0
  FastLED.addLeds<NEOPIXEL, LED_DATA_PIN>(leds, NUM_LEDS);
  FastLED.setBrightness(kLedBrightness);
  fill_solid(leds, NUM_LEDS, LED_COLOR_OFF);
  FastLED.show();
#endif

  if (!EEPROM.begin(EEPROM_SIZE)) {
    Serial.println(F("Failed to initialise EEPROM; continuing with defaults."));
  }

  loadConfigFromEEPROM();

  Serial1.begin(MIDI_BAUD_RATE, SERIAL_8N1, SERIAL_MIDI_RX, SERIAL_MIDI_TX);

  initializeMIDIControls();

  Control_Surface.begin();

#if OTA_ENABLED || WEB_CONFIG_ENABLED
  // Initialize WiFi (always on)
  loadWiFiCredentials();
  initializeWiFi();

  #if OTA_ENABLED
  if (wifiIsConnected()) {
    initializeOTA();
  }
  #endif

  #if WEB_CONFIG_ENABLED
  initializeWebServer();
  #endif
#endif

  Serial.println(F("Setup complete."));
}

void loop() {
#if OTA_ENABLED
  if (wifiIsConnected()) {
    handleOTA();
  }

  if (wifiInAPMode()) {
    wifiProcessDNS();
  }

  if (otaInProgress()) {
    return;
  }
#endif

#if WEB_CONFIG_ENABLED
  handleWebServerClient();
#endif

#if BANK_ENABLED && WEB_CONFIG_ENABLED
  checkBankSwitch();
#endif

  Control_Surface.loop();

#if USE_TRADITIONAL_LEDS
  // LED handling
#if BANK_ENABLED && WEB_CONFIG_ENABLED
  if (bankingEnabled && bankButton >= 0) {
    // Bank mode: show which bank is active
    // LED 1 (pin 1) = Bank 0, LED 2 (pin 2) = Bank 1
    digitalWrite(LED_PINS[0], currentBank == 0 ? HIGH : LOW);
    if (NUM_TRADITIONAL_LEDS > 1) {
      digitalWrite(LED_PINS[1], currentBank == 1 ? HIGH : LOW);
    }
  } else
#endif
  {
    // Non-bank mode or banking disabled: show button press activity
    bool anyButtonPressed = false;
    for (int i = 0; i < NUM_BUTTONS; i++) {
      if (buttons[i] != nullptr && buttons[i]->getButtonState() == Button::Pressed) {
        anyButtonPressed = true;
        break;
      }
    }
    for (int j = 0; j < NUM_TRADITIONAL_LEDS; j++) {
      digitalWrite(LED_PINS[j], anyButtonPressed ? HIGH : LOW);
    }
  }
#endif

#if 0 && USE_TRADITIONAL_LEDS
  // Old code - replaced above
#elif USE_TRADITIONAL_LEDS && 0
  // Button activity mode (no banking)
  bool anyButtonPressed = false;
  for (int i = 0; i < NUM_BUTTONS; i++) {
    if (buttons[i] != nullptr && buttons[i]->getButtonState() == Button::Pressed) {
      anyButtonPressed = true;
      break;
    }
  }
  for (int j = 0; j < NUM_TRADITIONAL_LEDS; j++) {
    digitalWrite(LED_PINS[j], anyButtonPressed ? HIGH : LOW);
  }
#endif

#if NUM_LEDS > 0
  // Addressable LED handling for button press
  for (int i = 0; i < NUM_BUTTONS; i++) {
    if (buttons[i] == nullptr) {
      continue;
    }

    if (buttons[i]->getButtonState() == Button::Falling) {
      for (int j = 0; j < NUM_LEDS; j++) {
        leds[j] = runtime_led_color_on;
      }
      FastLED.show();
    } else if (buttons[i]->getButtonState() == Button::Rising) {
      for (int j = 0; j < NUM_LEDS; j++) {
        leds[j] = runtime_led_color_off;
      }
      FastLED.show();
    }
  }
#endif
}