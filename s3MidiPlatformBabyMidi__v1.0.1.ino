/** 
 * MIDI Controller with User-Configurable Settings and OTA Updates
 * Originally written by PieterP, 2019-08-07  
 * https://github.com/tttapa/Control-Surface
 * 
 * To customize MIDI notes and CC numbers, edit the config.h file!
 * To use OTA updates, configure WiFi settings in config.h
 */

#include <FastLED.h>
#include <Control_Surface.h>  // Include the Control Surface library
#include "config.h"           // User configuration - EDIT THIS FILE TO CUSTOMIZE

#if OTA_ENABLED
#include <WiFi.h>
#include <ArduinoOTA.h>
#endif

#if WEB_CONFIG_ENABLED
#include <WebServer.h>
#include <EEPROM.h>
#endif

// Forward declarations
void initializeMIDIControls();
#if WEB_CONFIG_ENABLED
void reinitializeMIDIControls();
void initializeWebServer();
#endif
#if BANK_ENABLED && WEB_CONFIG_ENABLED
void switchToBank(int newBank);
#endif

// EEPROM configuration - moved outside conditional block
#define EEPROM_SIZE 2048  // Increased for bank storage
#define BUTTON_NOTES_ADDR 0
#define POT_CC_ADDR (NUM_BUTTONS * sizeof(int))
#define POT_TYPES_ADDR (POT_CC_ADDR + NUM_POTS * sizeof(int))
#define MIDI_CHANNEL_ADDR (POT_TYPES_ADDR + NUM_POTS * sizeof(int))
#define LED_COLOR_ON_ADDR (MIDI_CHANNEL_ADDR + sizeof(int))
#define LED_COLOR_OFF_ADDR (LED_COLOR_ON_ADDR + sizeof(uint32_t))
#define BANK_ENABLED_ADDR (LED_COLOR_OFF_ADDR + sizeof(uint32_t))
#define BANK_BUTTON_ADDR (BANK_ENABLED_ADDR + sizeof(int))
#define CURRENT_BANK_ADDR (BANK_BUTTON_ADDR + sizeof(int))
// Bank data starts here - each bank stores button notes and pot CC numbers
#define BANK_DATA_ADDR (CURRENT_BANK_ADDR + sizeof(int))
// Each bank uses: NUM_BUTTONS * sizeof(int) + NUM_POTS * sizeof(int) + NUM_POTS * sizeof(int)
#define BANK_SIZE ((NUM_BUTTONS + NUM_POTS + NUM_POTS) * sizeof(int))

// LED setup using configuration
CRGB leds[NUM_LEDS > 0 ? NUM_LEDS : 1];  // Ensure at least 1 element for array

// Runtime LED colors (will be loaded from EEPROM or use defaults)
CRGB runtime_led_color_on = LED_COLOR_ON;
CRGB runtime_led_color_off = LED_COLOR_OFF;

// MIDI Interfaces - ESP32-S3 SuperMini compatible
USBMIDI_Interface midi;
BluetoothMIDI_Interface bmidi;
HardwareSerialMIDI_Interface serialmidi {Serial1, MIDI_BAUD_RATE};

BidirectionalMIDI_PipeFactory<3> pipes;

// Dynamic arrays for MIDI controls
NoteButton* buttons[NUM_BUTTONS];
CCPotentiometer* ccPotentiometers[NUM_POTS];
PBPotentiometer* pbPotentiometers[NUM_POTS];

// Bank switching variables
#if BANK_ENABLED && WEB_CONFIG_ENABLED
int currentBank = 0;              // Current active bank (0-based)
bool bankingEnabled = false;      // Runtime enable/disable
int bankButton = BANK_BUTTON;     // Which button triggers bank change
unsigned long lastBankChange = 0; // Debounce for bank switching
const unsigned long BANK_DEBOUNCE = 300; // milliseconds
#endif

#if OTA_ENABLED
// WiFi and OTA status variables
bool wifiConnected = false;
bool otaInProgress = false;
unsigned long wifiConnectStart = 0;
bool wifiEnabled = false;
bool wifiSetupComplete = false;
unsigned long bootTime = 0;
const unsigned long WIFI_ENABLE_WINDOW = 5000; // 5 seconds

// Button sequence to enable WiFi: Hold button for 3 seconds during boot
const int WIFI_ENABLE_BUTTONS[] = {0}; // Button index (0-based)
const int WIFI_ENABLE_BUTTON_COUNT = 1;
const unsigned long WIFI_ENABLE_HOLD_TIME = 3000; // 3 seconds
#endif

#if OTA_ENABLED
// Initialize WiFi connection
void initializeWiFi() {
  Serial.print("Connecting to WiFi: ");
  Serial.println(WIFI_SSID);
  
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  
  wifiConnectStart = millis();
  
  // Show connecting status with blinking LED
  while (WiFi.status() != WL_CONNECTED && (millis() - wifiConnectStart < (WIFI_TIMEOUT_SECONDS * 1000))) {
    // Blink LEDs while connecting
    #if USE_TRADITIONAL_LEDS
    for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
      digitalWrite(LED_PINS[i], HIGH);
    }
    #endif
    #if NUM_LEDS > 0
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Blue;
    }
    FastLED.show();
    #endif
    delay(250);
    
    #if USE_TRADITIONAL_LEDS
    for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
      digitalWrite(LED_PINS[i], LOW);
    }
    #endif
    #if NUM_LEDS > 0
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = LED_COLOR_OFF;
    }
    FastLED.show();
    #endif
    delay(250);
    
    Serial.print(".");
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    Serial.println();
    Serial.print("WiFi connected! IP address: ");
    Serial.println(WiFi.localIP());
    
    // Show success with LEDs
    #if USE_TRADITIONAL_LEDS
    for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
      digitalWrite(LED_PINS[i], HIGH);
    }
    #endif
    #if NUM_LEDS > 0
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Green;
    }
    FastLED.show();
    #endif
    delay(1000);
    
    #if USE_TRADITIONAL_LEDS
    for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
      digitalWrite(LED_PINS[i], LOW);
    }
    #endif
    #if NUM_LEDS > 0
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = LED_COLOR_OFF;
    }
    FastLED.show();
    #endif
  } else {
    Serial.println();
    Serial.println("WiFi connection failed - continuing without OTA");
    wifiConnected = false;
    
    // Show failure with LEDs (rapid blinking)
    #if USE_TRADITIONAL_LEDS
    for(int flash = 0; flash < 5; flash++) {
      for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], HIGH);
      }
      delay(100);
      for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], LOW);
      }
      delay(100);
    }
    #endif
    #if NUM_LEDS > 0
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Red;
    }
    FastLED.show();
    delay(1000);
    
    // Clear LEDs
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = LED_COLOR_OFF;
    }
    FastLED.show();
    #endif
  }
}

// Initialize OTA updates
void initializeOTA() {
  if (!wifiConnected) return;
  
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.setPort(OTA_PORT);
  
  ArduinoOTA.onStart([]() {
    otaInProgress = true;
    String type;
    if (ArduinoOTA.getCommand() == U_FLASH) {
      type = "sketch";
    } else { // U_SPIFFS
      type = "filesystem";
    }
    Serial.println("Start updating " + type);
    
    // Show OTA start with LEDs
    #if USE_TRADITIONAL_LEDS
    for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
      digitalWrite(LED_PINS[i], HIGH);
    }
    #endif
    #if NUM_LEDS > 0
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Purple;
    }
    FastLED.show();
    #endif
  });
  
  ArduinoOTA.onEnd([]() {
    Serial.println("\nEnd");
    otaInProgress = false;
    
    // Show completion with LEDs
    #if USE_TRADITIONAL_LEDS
    for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
      digitalWrite(LED_PINS[i], HIGH);
    }
    #endif
    #if NUM_LEDS > 0
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::White;
    }
    FastLED.show();
    #endif
  });
  
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
    
    // Show progress with LED blinking
    int percentage = progress / (total / 100);
    #if USE_TRADITIONAL_LEDS
    // Blink LEDs faster as progress increases
    if(percentage % 10 == 0) {
      for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], !digitalRead(LED_PINS[i])); // Toggle
      }
    }
    #endif
    #if NUM_LEDS > 0
    int brightness = map(percentage, 0, 100, 10, 255);
    
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Purple;
      leds[i].fadeToBlackBy(255 - brightness);
    }
    FastLED.show();
    #endif
  });
  
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR) {
      Serial.println("Auth Failed");
    } else if (error == OTA_BEGIN_ERROR) {
      Serial.println("Begin Failed");
    } else if (error == OTA_CONNECT_ERROR) {
      Serial.println("Connect Failed");
    } else if (error == OTA_RECEIVE_ERROR) {
      Serial.println("Receive Failed");
    } else if (error == OTA_END_ERROR) {
      Serial.println("End Failed");
    }
    
    otaInProgress = false;
    
    // Show error with LEDs (rapid blinking)
    #if USE_TRADITIONAL_LEDS
    for(int flash = 0; flash < 10; flash++) {
      for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], HIGH);
      }
      delay(100);
      for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], LOW);
      }
      delay(100);
    }
    #endif
    #if NUM_LEDS > 0
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Red;
    }
    FastLED.show();
    delay(2000);
    #endif
  });
  
  ArduinoOTA.begin();
  Serial.println("OTA Ready");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}
#endif

void setup() {
  bootTime = millis();
  
  #if WEB_CONFIG_ENABLED
  EEPROM.begin(EEPROM_SIZE);
  loadConfigFromEEPROM();
  #endif
  
  initializeMIDIControls();
  
  Control_Surface | pipes | midi;
  Control_Surface | pipes | bmidi;
  Control_Surface | pipes | serialmidi;
  
  RelativeCCSender::setMode(relativeCCmode::REAPER_RELATIVE_1);
  
  // Initialize Control Surface FIRST
  Control_Surface.begin();
  
  // Long delay for USB enumeration
  delay(1000);
  
  // Configure Serial1 for MIDI
  Serial1.begin(MIDI_BAUD_RATE, SERIAL_8N1, SERIAL_MIDI_RX, SERIAL_MIDI_TX);
  
  // Initialize LED pins
  #if USE_TRADITIONAL_LEDS
  for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
    pinMode(LED_PINS[i], OUTPUT);
    digitalWrite(LED_PINS[i], LOW); // Start with LEDs off
  }
  #endif
  
  // Initialize addressable LED strip (always initialize if NUM_LEDS > 0)
  #if NUM_LEDS > 0
  FastLED.addLeds<WS2812B, LED_DATA_PIN, GRB>(leds, NUM_LEDS);
  
  // Clear all LEDs
  for(int i = 0; i < NUM_LEDS; i++) {
    leds[i] = runtime_led_color_off;
  }
  FastLED.show();
  #endif
  
  #if OTA_ENABLED
  // Auto-enable WiFi at startup
  wifiEnabled = true;
  wifiSetupComplete = true;
  
  Serial.println("Auto-starting WiFi connection...");
  
  // Initialize WiFi and OTA immediately
  initializeWiFi();
  if (wifiConnected) {
    initializeOTA();
    
    #if WEB_CONFIG_ENABLED
    initializeWebServer();
    #endif
  }
  #endif
  
  Serial.println("Setup complete!");
}

#if OTA_ENABLED
void checkWiFiEnableSequence() {
  // Check if we're still in the WiFi enable window
  if(millis() - bootTime > WIFI_ENABLE_WINDOW) {
    if(!wifiSetupComplete) {
      wifiSetupComplete = true;
      Serial.println("WiFi enable window closed");
    }
    return;
  }
  
  // Check if button is held down
  static unsigned long buttonPressStart = 0;
  static bool buttonWasPressed = false;
  
  bool buttonPressed = (buttons[0]->getButtonState() == Button::Pressed);
  
  if(buttonPressed && !buttonWasPressed) {
    // Button just pressed
    buttonPressStart = millis();
    buttonWasPressed = true;
  } else if(!buttonPressed && buttonWasPressed) {
    // Button just released
    buttonWasPressed = false;
  } else if(buttonPressed && buttonWasPressed) {
    // Button is being held
    if(millis() - buttonPressStart >= WIFI_ENABLE_HOLD_TIME && !wifiEnabled) {
      wifiEnabled = true;
      wifiSetupComplete = true;
      
      Serial.println("WiFi enable sequence detected (button held)!");
      
      // Flash LEDs to indicate WiFi enabling
      for(int flash = 0; flash < 3; flash++) {
        #if USE_TRADITIONAL_LEDS
        for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
          digitalWrite(LED_PINS[i], HIGH);
        }
        delay(200);
        for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
          digitalWrite(LED_PINS[i], LOW);
        }
        delay(200);
        #else
        for(int i = 0; i < NUM_LEDS; i++) {
          leds[i] = CRGB::Cyan;
        }
        FastLED.show();
        delay(200);
        
        for(int i = 0; i < NUM_LEDS; i++) {
          leds[i] = runtime_led_color_off;
        }
        FastLED.show();
        delay(200);
        #endif
      }
      
      // Initialize WiFi and OTA
      initializeWiFi();
      if (wifiConnected) {
        initializeOTA();
        
        #if WEB_CONFIG_ENABLED
        initializeWebServer();
        #endif
      }
    }
  }
}
#endif

#if WEB_CONFIG_ENABLED
WebServer webServer(WEB_SERVER_PORT);

// Runtime configuration arrays (will be loaded from EEPROM)
int runtime_button_notes[NUM_BUTTONS];
int runtime_pot_cc_numbers[NUM_POTS];
int runtime_pot_types[NUM_POTS];  // 0 = CC, 1 = Pitch Bend
int runtime_midi_channel = MIDI_CHANNEL;

#if BANK_ENABLED
// Bank configuration arrays - stores values for all banks
// Format: [bank][control_index]
int bank_button_notes[NUM_BANKS][NUM_BUTTONS];
int bank_pot_cc_numbers[NUM_BANKS][NUM_POTS];
int bank_pot_types[NUM_BANKS][NUM_POTS];
#endif

// Load configuration from EEPROM
void loadConfigFromEEPROM() {
  Serial.println("Loading configuration from EEPROM...");
  
  // Load button notes
  for(int i = 0; i < NUM_BUTTONS; i++) {
    EEPROM.get(BUTTON_NOTES_ADDR + i * sizeof(int), runtime_button_notes[i]);
    // Use default if EEPROM value is invalid (first boot)
    if(runtime_button_notes[i] < 0 || runtime_button_notes[i] > 127) {
      runtime_button_notes[i] = BUTTON_NOTES[i];
    }
  }
  
  // Load pot CC numbers
  for(int i = 0; i < NUM_POTS; i++) {
    EEPROM.get(POT_CC_ADDR + i * sizeof(int), runtime_pot_cc_numbers[i]);
    if(runtime_pot_cc_numbers[i] < 0 || runtime_pot_cc_numbers[i] > 127) {
      runtime_pot_cc_numbers[i] = POT_CC_NUMBERS[i];
    }
  }
  
  // Load pot types
  for(int i = 0; i < NUM_POTS; i++) {
    EEPROM.get(POT_TYPES_ADDR + i * sizeof(int), runtime_pot_types[i]);
    if(runtime_pot_types[i] < 0 || runtime_pot_types[i] > 1) {
      runtime_pot_types[i] = POT_TYPES[i];
    }
  }
  
  // Load MIDI channel
  EEPROM.get(MIDI_CHANNEL_ADDR, runtime_midi_channel);
  if(runtime_midi_channel < 1 || runtime_midi_channel > 16) {
    runtime_midi_channel = MIDI_CHANNEL;
  }
  
  // Load LED colors
  uint32_t colorOn, colorOff;
  EEPROM.get(LED_COLOR_ON_ADDR, colorOn);
  EEPROM.get(LED_COLOR_OFF_ADDR, colorOff);
  
  // Validate colors (if all zeros or all FFs, use defaults)
  if(colorOn == 0 || colorOn == 0xFFFFFFFF) {
    runtime_led_color_on = LED_COLOR_ON;
  } else {
    runtime_led_color_on = CRGB(colorOn);
  }
  
  if(colorOff == 0xFFFFFFFF) {
    runtime_led_color_off = LED_COLOR_OFF;
  } else {
    runtime_led_color_off = CRGB(colorOff);
  }
  
  #if BANK_ENABLED
  // Load bank configuration
  EEPROM.get(BANK_ENABLED_ADDR, bankingEnabled);
  EEPROM.get(BANK_BUTTON_ADDR, bankButton);
  EEPROM.get(CURRENT_BANK_ADDR, currentBank);
  
  // Validate bank settings
  if(bankButton < -1 || bankButton >= NUM_BUTTONS) {
    bankButton = BANK_BUTTON;
  }
  if(currentBank < 0 || currentBank >= NUM_BANKS) {
    currentBank = 0;
  }
  
  // Load bank data for all banks
  for(int bank = 0; bank < NUM_BANKS; bank++) {
    int bankOffset = BANK_DATA_ADDR + (bank * BANK_SIZE);
    
    // Load button notes for this bank
    for(int i = 0; i < NUM_BUTTONS; i++) {
      EEPROM.get(bankOffset + i * sizeof(int), bank_button_notes[bank][i]);
      if(bank_button_notes[bank][i] < 0 || bank_button_notes[bank][i] > 127) {
        bank_button_notes[bank][i] = BUTTON_NOTES[i];
      }
    }
    
    // Load pot CC numbers for this bank
    for(int i = 0; i < NUM_POTS; i++) {
      int offset = bankOffset + (NUM_BUTTONS * sizeof(int)) + (i * sizeof(int));
      EEPROM.get(offset, bank_pot_cc_numbers[bank][i]);
      if(bank_pot_cc_numbers[bank][i] < 0 || bank_pot_cc_numbers[bank][i] > 127) {
        bank_pot_cc_numbers[bank][i] = POT_CC_NUMBERS[i];
      }
    }
    
    // Load pot types for this bank
    for(int i = 0; i < NUM_POTS; i++) {
      int offset = bankOffset + (NUM_BUTTONS * sizeof(int)) + (NUM_POTS * sizeof(int)) + (i * sizeof(int));
      EEPROM.get(offset, bank_pot_types[bank][i]);
      if(bank_pot_types[bank][i] < 0 || bank_pot_types[bank][i] > 1) {
        bank_pot_types[bank][i] = POT_TYPES[i];
      }
    }
  }
  
  Serial.print("Banking ");
  Serial.print(bankingEnabled ? "enabled" : "disabled");
  if(bankingEnabled && bankButton >= 0) {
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

// Save configuration to EEPROM
void saveConfigToEEPROM() {
  Serial.println("Saving configuration to EEPROM...");
  
  for(int i = 0; i < NUM_BUTTONS; i++) {
    EEPROM.put(BUTTON_NOTES_ADDR + i * sizeof(int), runtime_button_notes[i]);
  }
  
  for(int i = 0; i < NUM_POTS; i++) {
    EEPROM.put(POT_CC_ADDR + i * sizeof(int), runtime_pot_cc_numbers[i]);
  }
  
  for(int i = 0; i < NUM_POTS; i++) {
    EEPROM.put(POT_TYPES_ADDR + i * sizeof(int), runtime_pot_types[i]);
  }
  
  EEPROM.put(MIDI_CHANNEL_ADDR, runtime_midi_channel);
  
  // Save LED colors as uint32_t
  uint32_t colorOn = (uint32_t)runtime_led_color_on;
  uint32_t colorOff = (uint32_t)runtime_led_color_off;
  EEPROM.put(LED_COLOR_ON_ADDR, colorOn);
  EEPROM.put(LED_COLOR_OFF_ADDR, colorOff);
  
  #if BANK_ENABLED
  // Save bank configuration
  EEPROM.put(BANK_ENABLED_ADDR, bankingEnabled);
  EEPROM.put(BANK_BUTTON_ADDR, bankButton);
  EEPROM.put(CURRENT_BANK_ADDR, currentBank);
  
  // Save bank data for all banks
  for(int bank = 0; bank < NUM_BANKS; bank++) {
    int bankOffset = BANK_DATA_ADDR + (bank * BANK_SIZE);
    
    // Save button notes for this bank
    for(int i = 0; i < NUM_BUTTONS; i++) {
      EEPROM.put(bankOffset + i * sizeof(int), bank_button_notes[bank][i]);
    }
    
    // Save pot CC numbers for this bank
    for(int i = 0; i < NUM_POTS; i++) {
      int offset = bankOffset + (NUM_BUTTONS * sizeof(int)) + (i * sizeof(int));
      EEPROM.put(offset, bank_pot_cc_numbers[bank][i]);
    }
    
    // Save pot types for this bank
    for(int i = 0; i < NUM_POTS; i++) {
      int offset = bankOffset + (NUM_BUTTONS * sizeof(int)) + (NUM_POTS * sizeof(int)) + (i * sizeof(int));
      EEPROM.put(offset, bank_pot_types[bank][i]);
    }
  }
  #endif
  
  EEPROM.commit();
  
  Serial.println("Configuration saved to EEPROM");
}

// Web server handlers
void handleRoot() {
  String html = R"(
<!DOCTYPE html>
<html>
<head>
    <title>MIDI Controller Configuration</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body { font-family: Arial, sans-serif; margin: 20px; background: #f0f0f0; }
        .container { max-width: 800px; margin: 0 auto; background: white; padding: 20px; border-radius: 10px; }
        h1 { color: #333; text-align: center; }
        .section { margin: 20px 0; padding: 15px; border: 1px solid #ddd; border-radius: 5px; }
        .section h2 { color: #555; margin-top: 0; }
        .control-group { display: flex; align-items: center; margin: 10px 0; }
        .control-group label { min-width: 120px; margin-right: 10px; }
        .control-group input { padding: 5px; border: 1px solid #ccc; border-radius: 3px; width: 80px; }
        .button { background: #4CAF50; color: white; padding: 10px 20px; border: none; border-radius: 5px; cursor: pointer; margin: 5px; }
        .button:hover { background: #45a049; }
        .status { padding: 10px; margin: 10px 0; border-radius: 5px; }
        .success { background: #d4edda; color: #155724; border: 1px solid #c3e6cb; }
        .info { background: #d1ecf1; color: #0c5460; border: 1px solid #bee5eb; }
    </style>
</head>
<body>
    <div class="container">
        <h1>MIDI Controller Configuration</h1>
        
        <div class="status info">
            <strong>Current IP:</strong> )" + WiFi.localIP().toString() + R"(
        </div>
        
        <form action="/save" method="POST">
            <div class="section">
                <h2>Button MIDI Notes</h2>
                <p>Set MIDI note numbers (0-127) for each button:</p>
)";

  // Add button note inputs
  for(int i = 0; i < NUM_BUTTONS; i++) {
    html += "<div class=\"control-group\">";
    html += "<label>Button " + String(i + 1) + ":</label>";
    html += "<input type=\"number\" name=\"btn" + String(i) + "\" value=\"" + String(runtime_button_notes[i]) + "\" min=\"0\" max=\"127\">";
    html += "<span style=\"margin-left: 10px; color: #666;\">Current: " + String(runtime_button_notes[i]) + "</span>";
    html += "</div>";
  }

  html += R"(
            html += R"(
            </div>
            
            <div class="section">
                <h2>Potentiometer Configuration</h2>
                <p>Configure each potentiometer as CC (Control Change) or Pitch Bend:</p>
)";

  // Add potentiometer configuration inputs
  for(int i = 0; i < NUM_POTS; i++) {
    html += "<div class=\"control-group\">";
    html += "<label>Pot " + String(i + 1) + ":</label>";
    html += "<select name=\"pottype" + String(i) + "\" style=\"padding: 5px; border: 1px solid #ccc; border-radius: 3px; width: 120px; margin-right: 10px;\">";
    html += "<option value=\"0\"" + String(runtime_pot_types[i] == 0 ? " selected" : "") + ">CC Control</option>";
    html += "<option value=\"1\"" + String(runtime_pot_types[i] == 1 ? " selected" : "") + ">Pitch Bend</option>";
    html += "</select>";
    
    // Only show CC number input if type is CC
    String ccDisplay = runtime_pot_types[i] == 0 ? "" : " style=\"display:none;\"";
    html += "<input type=\"number\" name=\"pot" + String(i) + "\" value=\"" + String(runtime_pot_cc_numbers[i]) + "\" min=\"0\" max=\"127\"" + ccDisplay + " id=\"potcc" + String(i) + "\">";
    html += "<span style=\"margin-left: 10px; color: #666;\">";
    if(runtime_pot_types[i] == 0) {
      html += "CC: " + String(runtime_pot_cc_numbers[i]);
    } else {
      html += "Pitch Bend";
    }
    html += "</span>";
    html += "</div>";
  }

  html += R"(
            </div>
            
            <div class="section">
                <h2>Global Settings</h2>
)";

  html += R"(
)";

  // Add potentiometer CC inputs
  for(int i = 0; i < NUM_POTS; i++) {
    html += "<div class=\"control-group\">";
    html += "<label>Pot " + String(i + 1) + ":</label>";
    html += "<input type=\"number\" name=\"pot" + String(i) + "\" value=\"" + String(runtime_pot_cc_numbers[i]) + "\" min=\"0\" max=\"127\">";
    html += "<span style=\"margin-left: 10px; color: #666;\">Current: " + String(runtime_pot_cc_numbers[i]) + "</span>";
    html += "</div>";
  }

  html += R"(
            </div>
            
            <div class="section">
                <h2>Global Settings</h2>
                <div class="control-group">
                    <label>MIDI Channel:</label>
                    <input type="number" name="channel" value=")" + String(runtime_midi_channel) + R"(" min="1" max="16">
                    <span style="margin-left: 10px; color: #666;">Current: )" + String(runtime_midi_channel) + R"(</span>
                </div>
            </div>
            
            )";
  
  #if BANK_ENABLED
  html += R"(
            <div class="section">
                <h2>Bank Switching</h2>
                <div class="control-group">
                    <label>Enable Banking:</label>
                    <input type="checkbox" name="bankEnabled" value="1" )" + String(bankingEnabled ? "checked" : "") + R"( style="width: 20px; height: 20px;">
                    <span style="margin-left: 10px; color: #666;">Allow switching between multiple MIDI mappings</span>
                </div>
                <div class="control-group">
                    <label>Bank Button:</label>
                    <select name="bankBtn" style="padding: 5px; border: 1px solid #ccc; border-radius: 3px;">
                        <option value="-1" )" + String(bankButton == -1 ? "selected" : "") + R"(>Disabled</option>
)";
  
  for(int i = 0; i < NUM_BUTTONS; i++) {
    html += "                        <option value=\"" + String(i) + "\"" + String(bankButton == i ? " selected" : "") + ">Button " + String(i + 1) + "</option>\n";
  }
  
  html += R"(
                    </select>
                    <span style="margin-left: 10px; color: #666;">Button to cycle through banks</span>
                </div>
                <div class="control-group">
                    <label>Current Bank:</label>
                    <span style="font-weight: bold; color: #2196F3;">)" + String(currentBank + 1) + R"( of )" + String(NUM_BANKS) + R"(</span>
                </div>
                
                <p style="margin-top: 15px; padding: 10px; background: #e3f2fd; border-left: 4px solid #2196F3; border-radius: 3px;">
                    <strong>Configure Banks:</strong> Select a bank below to configure its button notes and potentiometer CC numbers. 
                    Each bank can have different MIDI mappings. Click "Configure" to edit a specific bank.
                </p>
                
)";

  // Add bank configuration buttons
  for(int bank = 0; bank < NUM_BANKS; bank++) {
    html += "                <div class=\"control-group\">\n";
    html += "                    <label>Bank " + String(bank + 1) + ":</label>\n";
    html += "                    <button type=\"button\" class=\"button\" onclick=\"location.href='/bank?b=" + String(bank) + "'\">Configure Bank " + String(bank + 1) + "</button>\n";
    if(bank == currentBank) {
      html += "                    <span style=\"margin-left: 10px; color: #4CAF50; font-weight: bold;\">★ ACTIVE</span>\n";
    }
    html += "                </div>\n";
  }
  
  html += "            </div>\n";
  #endif
  
  html += R"(
            <div class="section">
                <h2>LED Colors</h2>
                <p>Set LED colors for button press and release states:</p>
                <div class="control-group">
                    <label>Button Pressed:</label>
                    <input type="color" name="colorOn" value="#)" + String(runtime_led_color_on.r, HEX) + String(runtime_led_color_on.g, HEX) + String(runtime_led_color_on.b, HEX) + R"(" style="width: 80px; height: 40px;">
                    <span style="margin-left: 10px; color: #666;">Current color when buttons are pressed</span>
                </div>
                <div class="control-group">
                    <label>Button Released:</label>
                    <input type="color" name="colorOff" value="#)" + String(runtime_led_color_off.r, HEX) + String(runtime_led_color_off.g, HEX) + String(runtime_led_color_off.b, HEX) + R"(" style="width: 80px; height: 40px;">
                    <span style="margin-left: 10px; color: #666;">Current color when no buttons pressed</span>
                </div>
            </div>
            
            <div style="text-align: center; margin: 20px 0;">
                <button type="submit" class="button">Save Configuration</button>
                <button type="button" class="button" onclick="location.href='/reset'">Reset to Defaults</button>
            </div>
        </form>
        
        <div class="section">
            <h2>MIDI Reference</h2>
            <p><strong>Common MIDI Notes:</strong> C4=60, D4=62, E4=64, F4=65, G4=67, A4=69, B4=71, C5=72</p>
            <p><strong>Common CC Numbers:</strong> Volume=7, Pan=10, Modulation=1, Expression=11, Sustain=64</p>
        </div>
    </div>
</body>
</html>
)";

  webServer.send(200, "text/html", html);
}

void handleSave() {
  Serial.println("Saving new configuration from web interface...");
  
  // Parse button notes
  for(int i = 0; i < NUM_BUTTONS; i++) {
    String paramName = "btn" + String(i);
    if(webServer.hasArg(paramName)) {
      int note = webServer.arg(paramName).toInt();
      if(note >= 0 && note <= 127) {
        runtime_button_notes[i] = note;
      }
    }
  }
  
  // Parse potentiometer types
  for(int i = 0; i < NUM_POTS; i++) {
    String paramName = "pottype" + String(i);
    if(webServer.hasArg(paramName)) {
      int type = webServer.arg(paramName).toInt();
      if(type == 0 || type == 1) {
        runtime_pot_types[i] = type;
      }
    }
  }
  
  // Parse potentiometer CC numbers
  for(int i = 0; i < NUM_POTS; i++) {
    String paramName = "pot" + String(i);
    if(webServer.hasArg(paramName)) {
      int cc = webServer.arg(paramName).toInt();
      if(cc >= 0 && cc <= 127) {
        runtime_pot_cc_numbers[i] = cc;
      }
    }
  }
  
  // Parse MIDI channel
  if(webServer.hasArg("channel")) {
    int channel = webServer.arg("channel").toInt();
    if(channel >= 1 && channel <= 16) {
      runtime_midi_channel = channel;
    }
  }
  
  #if BANK_ENABLED
  // Parse bank settings
  bankingEnabled = webServer.hasArg("bankEnabled");
  
  if(webServer.hasArg("bankBtn")) {
    int btn = webServer.arg("bankBtn").toInt();
    if(btn >= -1 && btn < NUM_BUTTONS) {
      bankButton = btn;
    }
  }
  #endif
  
  // Parse LED colors
  if(webServer.hasArg("colorOn")) {
    String colorStr = webServer.arg("colorOn");
    // Remove # if present
    if(colorStr.startsWith("#")) {
      colorStr = colorStr.substring(1);
    }
    // Parse hex color
    long colorValue = strtol(colorStr.c_str(), NULL, 16);
    runtime_led_color_on = CRGB((colorValue >> 16) & 0xFF, (colorValue >> 8) & 0xFF, colorValue & 0xFF);
  }
  
  if(webServer.hasArg("colorOff")) {
    String colorStr = webServer.arg("colorOff");
    // Remove # if present
    if(colorStr.startsWith("#")) {
      colorStr = colorStr.substring(1);
    }
    // Parse hex color
    long colorValue = strtol(colorStr.c_str(), NULL, 16);
    runtime_led_color_off = CRGB((colorValue >> 16) & 0xFF, (colorValue >> 8) & 0xFF, colorValue & 0xFF);
  }
  
  // Save to EEPROM
  saveConfigToEEPROM();
  
  // Reinitialize MIDI controls with new settings
  reinitializeMIDIControls();
  
  String html = R"(
<!DOCTYPE html>
<html>
<head>
    <title>Configuration Saved</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <meta http-equiv="refresh" content="3;url=/">
    <style>
        body { font-family: Arial, sans-serif; margin: 20px; background: #f0f0f0; text-align: center; }
        .container { max-width: 600px; margin: 0 auto; background: white; padding: 40px; border-radius: 10px; }
        .success { background: #d4edda; color: #155724; padding: 20px; border-radius: 5px; margin: 20px 0; }
    </style>
</head>
<body>
    <div class="container">
        <h1>Configuration Saved!</h1>
        <div class="success">
            Your MIDI controller settings have been updated successfully!
        </div>
        <p>You will be redirected back to the configuration page in 3 seconds...</p>
        <a href="/">← Back to Configuration</a>
    </div>
</body>
</html>
)";

  webServer.send(200, "text/html", html);
}

void handleReset() {
  Serial.println("Resetting configuration to defaults...");
  
  // Reset to defaults
  for(int i = 0; i < NUM_BUTTONS; i++) {
    runtime_button_notes[i] = BUTTON_NOTES[i];
  }
  for(int i = 0; i < NUM_POTS; i++) {
    runtime_pot_cc_numbers[i] = POT_CC_NUMBERS[i];
    runtime_pot_types[i] = POT_TYPES[i];
  }
  runtime_midi_channel = MIDI_CHANNEL;
  runtime_led_color_on = LED_COLOR_ON;
  runtime_led_color_off = LED_COLOR_OFF;
  
  saveConfigToEEPROM();
  reinitializeMIDIControls();
  
  webServer.sendHeader("Location", "/");
  webServer.send(302, "text/plain", "");
}

#if BANK_ENABLED
// Handle bank configuration page
void handleBank() {
  if(!webServer.hasArg("b")) {
    webServer.send(400, "text/plain", "Bank parameter missing");
    return;
  }
  
  int bank = webServer.arg("b").toInt();
  if(bank < 0 || bank >= NUM_BANKS) {
    webServer.send(400, "text/plain", "Invalid bank number");
    return;
  }
  
  String html = R"(
<!DOCTYPE html>
<html>
<head>
    <title>Configure Bank )" + String(bank + 1) + R"(</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body { font-family: Arial, sans-serif; margin: 20px; background: #f0f0f0; }
        .container { max-width: 800px; margin: 0 auto; background: white; padding: 20px; border-radius: 10px; }
        h1 { color: #333; text-align: center; }
        .section { margin: 20px 0; padding: 15px; background: #f9f9f9; border-radius: 5px; }
        .control-group { margin: 10px 0; display: flex; align-items: center; }
        label { width: 120px; font-weight: bold; }
        input[type="number"] { padding: 5px; border: 1px solid #ccc; border-radius: 3px; width: 80px; }
        select { padding: 5px; border: 1px solid #ccc; border-radius: 3px; }
        .button { padding: 10px 20px; background: #2196F3; color: white; border: none; border-radius: 5px; cursor: pointer; font-size: 16px; }
        .button:hover { background: #1976D2; }
        .info { background: #e3f2fd; border-left: 4px solid #2196F3; padding: 10px; margin: 10px 0; border-radius: 3px; }
    </style>
</head>
<body>
    <div class="container">
        <h1>Configure Bank )" + String(bank + 1) + R"(</h1>
        
        <div class="info">
            <strong>Editing Bank )" + String(bank + 1) + R"( of )" + String(NUM_BANKS) + R"(</strong><br>
            Configure MIDI notes and CC numbers for this bank. These settings will be active when you switch to this bank.
        </div>
        
        <form action="/saveBank" method="POST">
            <input type="hidden" name="bank" value=")" + String(bank) + R"(">
            
            <div class="section">
                <h2>Button MIDI Notes</h2>
)";

  // Add button inputs for this bank
  for(int i = 0; i < NUM_BUTTONS; i++) {
    html += "<div class=\"control-group\">";
    html += "<label>Button " + String(i + 1) + ":</label>";
    html += "<input type=\"number\" name=\"btn" + String(i) + "\" value=\"" + String(bank_button_notes[bank][i]) + "\" min=\"0\" max=\"127\">";
    
    if(i == bankButton) {
      html += "<span style=\"margin-left: 10px; color: #ff9800; font-weight: bold;\">★ Bank Button</span>";
    }
    html += "</div>";
  }
  
  html += R"(
            </div>
            
            <div class="section">
                <h2>Potentiometer Configuration</h2>
)";

  // Add pot inputs for this bank
  for(int i = 0; i < NUM_POTS; i++) {
    html += "<div class=\"control-group\">";
    html += "<label>Pot " + String(i + 1) + ":</label>";
    html += "<select name=\"pottype" + String(i) + "\" style=\"width: 120px; margin-right: 10px;\">";
    html += "<option value=\"0\"" + String(bank_pot_types[bank][i] == 0 ? " selected" : "") + ">CC Control</option>";
    html += "<option value=\"1\"" + String(bank_pot_types[bank][i] == 1 ? " selected" : "") + ">Pitch Bend</option>";
    html += "</select>";
    html += "<input type=\"number\" name=\"pot" + String(i) + "\" value=\"" + String(bank_pot_cc_numbers[bank][i]) + "\" min=\"0\" max=\"127\">";
    html += "</div>";
  }
  
  html += R"(
            </div>
            
            <div style="text-align: center; margin: 20px 0;">
                <button type="submit" class="button">Save Bank Configuration</button>
                <button type="button" class="button" onclick="location.href='/'">← Back to Main Config</button>
            </div>
        </form>
    </div>
</body>
</html>
)";

  webServer.send(200, "text/html", html);
}

// Handle saving bank configuration
void handleSaveBank() {
  if(!webServer.hasArg("bank")) {
    webServer.send(400, "text/plain", "Bank parameter missing");
    return;
  }
  
  int bank = webServer.arg("bank").toInt();
  if(bank < 0 || bank >= NUM_BANKS) {
    webServer.send(400, "text/plain", "Invalid bank number");
    return;
  }
  
  Serial.print("Saving configuration for bank ");
  Serial.println(bank + 1);
  
  // Parse button notes for this bank
  for(int i = 0; i < NUM_BUTTONS; i++) {
    String paramName = "btn" + String(i);
    if(webServer.hasArg(paramName)) {
      int note = webServer.arg(paramName).toInt();
      if(note >= 0 && note <= 127) {
        bank_button_notes[bank][i] = note;
      }
    }
  }
  
  // Parse pot types and CC numbers for this bank
  for(int i = 0; i < NUM_POTS; i++) {
    String typeParam = "pottype" + String(i);
    if(webServer.hasArg(typeParam)) {
      int type = webServer.arg(typeParam).toInt();
      if(type == 0 || type == 1) {
        bank_pot_types[bank][i] = type;
      }
    }
    
    String ccParam = "pot" + String(i);
    if(webServer.hasArg(ccParam)) {
      int cc = webServer.arg(ccParam).toInt();
      if(cc >= 0 && cc <= 127) {
        bank_pot_cc_numbers[bank][i] = cc;
      }
    }
  }
  
  // Save to EEPROM
  saveConfigToEEPROM();
  
  // If this is the current bank, reload the controls
  if(bank == currentBank && bankingEnabled) {
    switchToBank(bank);
  }
  
  String html = R"(
<!DOCTYPE html>
<html>
<head>
    <title>Bank Saved</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <meta http-equiv="refresh" content="2;url=/">
    <style>
        body { font-family: Arial, sans-serif; margin: 20px; background: #f0f0f0; text-align: center; }
        .container { max-width: 600px; margin: 0 auto; background: white; padding: 40px; border-radius: 10px; }
        .success { background: #d4edda; color: #155724; padding: 20px; border-radius: 5px; margin: 20px 0; }
    </style>
</head>
<body>
    <div class="container">
        <h1>Bank )" + String(bank + 1) + R"( Saved!</h1>
        <div class="success">
            Bank configuration has been updated successfully!
        </div>
        <p>Redirecting back to main configuration...</p>
    </div>
</body>
</html>
)";

  webServer.send(200, "text/html", html);
}
#endif

void initializeWebServer() {
  webServer.on("/", handleRoot);
  webServer.on("/save", HTTP_POST, handleSave);
  webServer.on("/reset", handleReset);
  
  #if BANK_ENABLED
  webServer.on("/bank", handleBank);
  webServer.on("/saveBank", HTTP_POST, handleSaveBank);
  #endif
  
  webServer.begin();
  Serial.println("Web server started on port " + String(WEB_SERVER_PORT));
  Serial.println("Open http://" + WiFi.localIP().toString() + " in your browser");
}

// Reinitialize MIDI controls with new settings
void reinitializeMIDIControls() {
  Serial.println("Reinitializing MIDI controls with new settings...");
  
  // Delete old controls
  for(int i = 0; i < NUM_BUTTONS; i++) {
    if(buttons[i] != nullptr) {
      delete buttons[i];
    }
  }
  for(int i = 0; i < NUM_POTS; i++) {
    if(ccPotentiometers[i] != nullptr) {
      delete ccPotentiometers[i];
      ccPotentiometers[i] = nullptr;
    }
    if(pbPotentiometers[i] != nullptr) {
      delete pbPotentiometers[i];
      pbPotentiometers[i] = nullptr;
    }
  }
  
  // Create new controls with runtime settings
  for(int i = 0; i < NUM_BUTTONS; i++) {
    buttons[i] = new NoteButton(
      BUTTON_PINS[i], 
      {runtime_button_notes[i], Channel_1 + (runtime_midi_channel - 1)}
    );
  }
  
  for(int i = 0; i < NUM_POTS; i++) {
    if(runtime_pot_types[i] == 0) {
      // CC Control
      ccPotentiometers[i] = new CCPotentiometer(
        POT_PINS[i], 
        {runtime_pot_cc_numbers[i], Channel_1 + (runtime_midi_channel - 1)}
      );
      pbPotentiometers[i] = nullptr;
    } else {
      // Pitch Bend
      pbPotentiometers[i] = new PBPotentiometer(
        POT_PINS[i], 
        Channel_1 + (runtime_midi_channel - 1)
      );
      ccPotentiometers[i] = nullptr;
    }
  }
  
  Serial.println("MIDI controls reinitialized with new settings!");
}
#endif

// Function to initialize MIDI controls from configuration
void initializeMIDIControls() {
  Serial.println("Initializing MIDI controls...");
  
  #if WEB_CONFIG_ENABLED
  
  #if BANK_ENABLED
  // If banking is enabled, load current bank data into runtime arrays
  if(bankingEnabled) {
    for(int i = 0; i < NUM_BUTTONS; i++) {
      // Skip bank button - it keeps its original function
      if(i != bankButton) {
        runtime_button_notes[i] = bank_button_notes[currentBank][i];
      }
    }
    
    for(int i = 0; i < NUM_POTS; i++) {
      runtime_pot_cc_numbers[i] = bank_pot_cc_numbers[currentBank][i];
      runtime_pot_types[i] = bank_pot_types[currentBank][i];
    }
  }
  #endif
  
  // Use runtime settings if web config is enabled
  for(int i = 0; i < NUM_BUTTONS; i++) {
    buttons[i] = new NoteButton(
      BUTTON_PINS[i], 
      {runtime_button_notes[i], Channel_1 + (runtime_midi_channel - 1)}
    );
  }
  
  for(int i = 0; i < NUM_POTS; i++) {
    if(runtime_pot_types[i] == 0) {
      // CC Control
      ccPotentiometers[i] = new CCPotentiometer(
        POT_PINS[i], 
        {runtime_pot_cc_numbers[i], Channel_1 + (runtime_midi_channel - 1)}
      );
      pbPotentiometers[i] = nullptr;
    } else {
      // Pitch Bend
      pbPotentiometers[i] = new PBPotentiometer(
        POT_PINS[i], 
        Channel_1 + (runtime_midi_channel - 1)
      );
      ccPotentiometers[i] = nullptr;
    }
  }
  #else
  // Use compile-time settings if web config is disabled
  for(int i = 0; i < NUM_BUTTONS; i++) {
    buttons[i] = new NoteButton(
      BUTTON_PINS[i], 
      {BUTTON_NOTES[i], Channel_1 + (MIDI_CHANNEL - 1)}
    );
  }
  
  for(int i = 0; i < NUM_POTS; i++) {
    if(POT_TYPES[i] == 0) {
      // CC Control
      ccPotentiometers[i] = new CCPotentiometer(
        POT_PINS[i], 
        {POT_CC_NUMBERS[i], Channel_1 + (MIDI_CHANNEL - 1)}
      );
      pbPotentiometers[i] = nullptr;
    } else {
      // Pitch Bend
      pbPotentiometers[i] = new PBPotentiometer(
        POT_PINS[i], 
        Channel_1 + (MIDI_CHANNEL - 1)
      );
      ccPotentiometers[i] = nullptr;
    }
  }
  #endif
  
  Serial.println("MIDI controls initialized successfully!");
}

#if BANK_ENABLED && WEB_CONFIG_ENABLED
// Switch to a specific bank
void switchToBank(int newBank) {
  if(newBank < 0 || newBank >= NUM_BANKS || newBank == currentBank) {
    return;
  }
  
  Serial.print("Switching from bank ");
  Serial.print(currentBank + 1);
  Serial.print(" to bank ");
  Serial.println(newBank + 1);
  
  currentBank = newBank;
  
  // Copy bank data to runtime arrays
  for(int i = 0; i < NUM_BUTTONS; i++) {
    // Skip the bank button itself
    if(i != bankButton) {
      runtime_button_notes[i] = bank_button_notes[currentBank][i];
    }
  }
  
  for(int i = 0; i < NUM_POTS; i++) {
    runtime_pot_cc_numbers[i] = bank_pot_cc_numbers[currentBank][i];
    runtime_pot_types[i] = bank_pot_types[currentBank][i];
  }
  
  // Reinitialize MIDI controls with new bank settings
  reinitializeMIDIControls();
  
  // Visual feedback: flash LED indicating bank number
  for(int flash = 0; flash < newBank + 1; flash++) {
    #if USE_TRADITIONAL_LEDS
    for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
      digitalWrite(LED_PINS[i], HIGH);
    }
    #endif
    #if NUM_LEDS > 0
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Green;
    }
    FastLED.show();
    #endif
    delay(150);
    
    #if USE_TRADITIONAL_LEDS
    for(int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
      digitalWrite(LED_PINS[i], LOW);
    }
    #endif
    #if NUM_LEDS > 0
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = runtime_led_color_off;
    }
    FastLED.show();
    #endif
    delay(150);
  }
  
  // Save current bank to EEPROM
  EEPROM.put(CURRENT_BANK_ADDR, currentBank);
  EEPROM.commit();
}

// Check if bank button was pressed
void checkBankSwitch() {
  if(!bankingEnabled || bankButton < 0 || bankButton >= NUM_BUTTONS) {
    return;
  }
  
  // Check for button press with debounce
  if(buttons[bankButton]->getButtonState() == Button::Pressed) {
    unsigned long now = millis();
    if(now - lastBankChange > BANK_DEBOUNCE) {
      lastBankChange = now;
      
      // Cycle to next bank
      int nextBank = (currentBank + 1) % NUM_BANKS;
      switchToBank(nextBank);
    }
  }
}
#endif

void loop() {
  #if OTA_ENABLED
  // Handle OTA updates if WiFi is connected
  if (wifiConnected) {
    ArduinoOTA.handle();
    
    #if WEB_CONFIG_ENABLED
    webServer.handleClient();
    #endif
  }
  
  // Don't process MIDI during OTA update
  if (otaInProgress) {
    return;
  }
  #endif
  
  #if BANK_ENABLED && WEB_CONFIG_ENABLED
  // Check for bank switching
  checkBankSwitch();
  #endif
  
  Control_Surface.loop(); 
  
  // Handle button states and LEDs - only button activity controls LEDs
  for(int i = 0; i < NUM_BUTTONS; i++) {
    if (buttons[i]->getButtonState() == Button::Falling) {
      // Button pressed - turn on all LEDs
      #if USE_TRADITIONAL_LEDS
      for(int j = 0; j < NUM_TRADITIONAL_LEDS; j++) {
        digitalWrite(LED_PINS[j], HIGH);
      }
      #endif
      #if NUM_LEDS > 0
      for(int j = 0; j < NUM_LEDS; j++) {
        leds[j] = runtime_led_color_on;
      }
      FastLED.show();
      #endif
    } else if(buttons[i]->getButtonState() == Button::Rising) {
      // Button released - turn off all LEDs
      #if USE_TRADITIONAL_LEDS
      for(int j = 0; j < NUM_TRADITIONAL_LEDS; j++) {
        digitalWrite(LED_PINS[j], LOW);
      }
      #endif
      #if NUM_LEDS > 0
      for(int j = 0; j < NUM_LEDS; j++) {
        leds[j] = runtime_led_color_off;
      }
      FastLED.show();
      #endif
    }
  }
}