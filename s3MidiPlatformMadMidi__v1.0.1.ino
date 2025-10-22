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

// EEPROM configuration - moved outside conditional block
#define EEPROM_SIZE 512
#define BUTTON_NOTES_ADDR 0
#define POT_CC_ADDR (NUM_BUTTONS * sizeof(int))
#define POT_TYPES_ADDR (POT_CC_ADDR + NUM_POTS * sizeof(int))
#define MIDI_CHANNEL_ADDR (POT_TYPES_ADDR + NUM_POTS * sizeof(int))
#define LED_COLOR_ON_ADDR (MIDI_CHANNEL_ADDR + sizeof(int))
#define LED_COLOR_OFF_ADDR (LED_COLOR_ON_ADDR + sizeof(uint32_t))

// LED setup using configuration
CRGB leds[NUM_LEDS];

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

#if OTA_ENABLED
// WiFi and OTA status variables
bool wifiConnected = false;
bool otaInProgress = false;
unsigned long wifiConnectStart = 0;
bool wifiEnabled = false;
bool wifiSetupComplete = false;
unsigned long bootTime = 0;
const unsigned long WIFI_ENABLE_WINDOW = 5000; // 5 seconds

// Button sequence to enable WiFi: Press buttons 1, 2, and 3 simultaneously
const int WIFI_ENABLE_BUTTONS[] = {0, 1, 2}; // Button indices (0-based)
const int WIFI_ENABLE_BUTTON_COUNT = 3;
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
    // Blink blue while connecting
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Blue;
    }
    FastLED.show();
    delay(250);
    
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = LED_COLOR_OFF;
    }
    FastLED.show();
    delay(250);
    
    Serial.print(".");
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    Serial.println();
    Serial.print("WiFi connected! IP address: ");
    Serial.println(WiFi.localIP());
    
    // Show success with green LEDs
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Green;
    }
    FastLED.show();
    delay(1000);
    
    // Clear LEDs
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = LED_COLOR_OFF;
    }
    FastLED.show();
  } else {
    Serial.println();
    Serial.println("WiFi connection failed - continuing without OTA");
    wifiConnected = false;
    
    // Show failure with red LEDs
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
    
    // Show OTA start with purple LEDs
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Purple;
    }
    FastLED.show();
  });
  
  ArduinoOTA.onEnd([]() {
    Serial.println("\nEnd");
    otaInProgress = false;
    
    // Show completion with white LEDs
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::White;
    }
    FastLED.show();
  });
  
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
    
    // Show progress with LED brightness
    int percentage = progress / (total / 100);
    int brightness = map(percentage, 0, 100, 10, 255);
    
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Purple;
      leds[i].fadeToBlackBy(255 - brightness);
    }
    FastLED.show();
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
    
    // Show error with red LEDs
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Red;
    }
    FastLED.show();
    delay(2000);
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
  
  // Initialize LED strip using configuration
  FastLED.addLeds<WS2812B, LED_DATA_PIN, GRB>(leds, NUM_LEDS);
  
  // Clear all LEDs
  for(int i = 0; i < NUM_LEDS; i++) {
    leds[i] = runtime_led_color_off;
  }
  FastLED.show();
  
  #if OTA_ENABLED
  // Flash LEDs yellow to indicate WiFi enable window is active (5 seconds)
  for(int flash = 0; flash < 2; flash++) {
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Yellow;
    }
    FastLED.show();
    delay(150);
    
    for(int i = 0; i < NUM_LEDS; i++) {
      leds[i] = runtime_led_color_off;
    }
    FastLED.show();
    delay(150);
  }
  
  Serial.println("Press buttons 1+2+3 together within 5 seconds to enable WiFi");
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
  
  // Check if all required buttons are pressed
  bool allPressed = true;
  for(int i = 0; i < WIFI_ENABLE_BUTTON_COUNT; i++) {
    int buttonIndex = WIFI_ENABLE_BUTTONS[i];
    if(buttons[buttonIndex]->getButtonState() != Button::Pressed) {
      allPressed = false;
      break;
    }
  }
  
  // If sequence detected and WiFi not already enabled
  if(allPressed && !wifiEnabled) {
    wifiEnabled = true;
    wifiSetupComplete = true;
    
    Serial.println("WiFi enable sequence detected!");
    
    // Flash LEDs cyan to indicate WiFi enabling
    for(int flash = 0; flash < 3; flash++) {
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
#endif

#if WEB_CONFIG_ENABLED
WebServer webServer(WEB_SERVER_PORT);

// Runtime configuration arrays (will be loaded from EEPROM)
int runtime_button_notes[NUM_BUTTONS];
int runtime_pot_cc_numbers[NUM_POTS];
int runtime_pot_types[NUM_POTS];  // 0 = CC, 1 = Pitch Bend
int runtime_midi_channel = MIDI_CHANNEL;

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

void initializeWebServer() {
  webServer.on("/", handleRoot);
  webServer.on("/save", HTTP_POST, handleSave);
  webServer.on("/reset", handleReset);
  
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

void loop() {
  #if OTA_ENABLED
  // Check for WiFi enable sequence during boot window
  if(!wifiSetupComplete) {
    checkWiFiEnableSequence();
  }
  
  // Handle OTA updates only if WiFi is enabled
  if (wifiEnabled && wifiConnected) {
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
  
  Control_Surface.loop(); 
  
  // Handle button states and LEDs dynamically
  for(int i = 0; i < NUM_BUTTONS; i++) {
    if (buttons[i]->getButtonState() == Button::Falling) {
      // Button pressed - turn on LEDs with runtime color
      for(int j = 0; j < NUM_LEDS; j++) {
        leds[j] = runtime_led_color_on;
      }
      FastLED.show();
    } else if(buttons[i]->getButtonState() == Button::Rising) {
      // Button released - turn off LEDs with runtime color
      for(int j = 0; j < NUM_LEDS; j++) {
        leds[j] = runtime_led_color_off;
      }
      FastLED.show();
    }
  }
}