#include <Arduino.h>
#include <EEPROM.h>
#include <FastLED.h>
#include "wifi_manager.h"
#include "eeprom_map.h"
#include "led_utils.h"
#include "runtime_state.h"
#include "midi_controls.h"
#if WEB_CONFIG_ENABLED
#include "web_config.h"
#endif

#if OTA_ENABLED || WEB_CONFIG_ENABLED
static bool wifiConnected = false;
static bool apMode = false;
static bool wifiEnabled = false;
static bool wifiSetupCompleteFlag = false;
static unsigned long bootTime = 0;
static unsigned long wifiConnectStart = 0;
static String savedSSID;
static String savedPassword;
#if OTA_ENABLED
static constexpr unsigned long WIFI_ENABLE_WINDOW = 5000;
static constexpr unsigned long WIFI_ENABLE_HOLD_TIME = 3000;
#endif
#if WEB_CONFIG_ENABLED
static DNSServer dnsServer;
static constexpr byte DNS_PORT = 53;
#endif
#endif

#if OTA_ENABLED
static bool otaInProgressFlag = false;
#endif

#if OTA_ENABLED || WEB_CONFIG_ENABLED
String getSavedSSID() {
  return savedSSID;
}

String getSavedPassword() {
  return savedPassword;
}

void loadWiFiCredentials() {
  char ssidBuf[64] = {0};
  char passBuf[64] = {0};

  for (int i = 0; i < 63; i++) {
    ssidBuf[i] = EEPROM.read(WIFI_SSID_ADDR + i);
    if (ssidBuf[i] == 0) break;
  }
  for (int i = 0; i < 63; i++) {
    passBuf[i] = EEPROM.read(WIFI_PASSWORD_ADDR + i);
    if (passBuf[i] == 0) break;
  }

  savedSSID = String(ssidBuf);
  savedPassword = String(passBuf);

  if (savedSSID.length() == 0 || savedSSID[0] == static_cast<char>(0xFF)) {
    savedSSID = "";
    savedPassword = "";
  }
}

void saveWiFiCredentials(const String &ssid, const String &password) {
  for (int i = 0; i < 64; i++) {
    EEPROM.write(WIFI_SSID_ADDR + i, 0);
    EEPROM.write(WIFI_PASSWORD_ADDR + i, 0);
  }

  for (unsigned int i = 0; i < ssid.length() && i < 63; i++) {
    EEPROM.write(WIFI_SSID_ADDR + i, ssid[i]);
  }
  for (unsigned int i = 0; i < password.length() && i < 63; i++) {
    EEPROM.write(WIFI_PASSWORD_ADDR + i, password[i]);
  }

  EEPROM.commit();
  savedSSID = ssid;
  savedPassword = password;
}

void initializeWiFi() {
  wifiConnected = false;
  apMode = false;

  if (savedSSID.length() > 0) {
    Serial.print("Connecting to WiFi: ");
    Serial.println(savedSSID);

    WiFi.mode(WIFI_STA);
    WiFi.begin(savedSSID.c_str(), savedPassword.c_str());

    wifiConnectStart = millis();

    while (WiFi.status() != WL_CONNECTED && (millis() - wifiConnectStart < (WIFI_TIMEOUT_SECONDS * 1000))) {
#if USE_TRADITIONAL_LEDS
      for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], HIGH);
      }
#endif
#if NUM_LEDS > 0
      for (int i = 0; i < NUM_LEDS; i++) {
        leds[i] = CRGB::Blue;
      }
      FastLED.show();
#endif
      delay(250);

#if USE_TRADITIONAL_LEDS
      for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], LOW);
      }
#endif
#if NUM_LEDS > 0
      for (int i = 0; i < NUM_LEDS; i++) {
        leds[i] = runtime_led_color_off;
      }
      FastLED.show();
#endif
      delay(250);
      Serial.print('.');
    }

    if (WiFi.status() == WL_CONNECTED) {
      wifiConnected = true;
      Serial.println();
      Serial.print("WiFi connected! IP: ");
      Serial.println(WiFi.localIP());

#if OTA_ENABLED
      if (MDNS.begin(OTA_HOSTNAME)) {
        Serial.print("Access web config at: http://");
        Serial.print(OTA_HOSTNAME);
        Serial.println(".local");
        MDNS.addService("http", "tcp", WEB_SERVER_PORT);
      }
#endif

#if USE_TRADITIONAL_LEDS
      for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], HIGH);
      }
#endif
#if NUM_LEDS > 0
      for (int i = 0; i < NUM_LEDS; i++) {
        leds[i] = CRGB::Green;
      }
      FastLED.show();
#endif
      delay(1000);

#if USE_TRADITIONAL_LEDS
      for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], LOW);
      }
#endif
#if NUM_LEDS > 0
      for (int i = 0; i < NUM_LEDS; i++) {
        leds[i] = runtime_led_color_off;
      }
      FastLED.show();
#endif
      return;
    }

    Serial.println();
    Serial.println("WiFi connection failed - starting AP mode");
  } else {
    Serial.println("No WiFi credentials saved - starting AP mode");
  }

  apMode = true;
  String apSSID = String(OTA_HOSTNAME) + "_Setup";
  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSSID.c_str());

  IPAddress IP = WiFi.softAPIP();
  Serial.print("AP Mode started: ");
  Serial.println(apSSID);
  Serial.print("AP IP address: ");
  Serial.println(IP);
  Serial.println("Connect to this network and go to http://192.168.4.1");

#if WEB_CONFIG_ENABLED
  dnsServer.start(DNS_PORT, "*", IP);
#endif

#if NUM_LEDS > 0
  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i] = CRGB::Purple;
  }
  FastLED.show();
#endif
}

bool wifiIsConnected() {
  return wifiConnected;
}

bool wifiInAPMode() {
  return apMode;
}

void wifiProcessDNS() {
#if WEB_CONFIG_ENABLED
  if (apMode) {
    dnsServer.processNextRequest();
  }
#endif
}

bool wifiIsEnabled() {
  return wifiEnabled;
}

void wifiSetEnabled(bool value) {
  wifiEnabled = value;
}

bool wifiSetupComplete() {
  return wifiSetupCompleteFlag;
}

void wifiMarkSetupComplete(bool value) {
  wifiSetupCompleteFlag = value;
}

unsigned long wifiBootTime() {
  return bootTime;
}

void wifiSetBootTime(unsigned long value) {
  bootTime = value;
}

DNSServer &wifiDnsServer() {
#if WEB_CONFIG_ENABLED
  return dnsServer;
#else
  static DNSServer dummy;
  return dummy;
#endif
}
#endif

#if OTA_ENABLED
void initializeOTA() {
  if (!wifiConnected) {
    return;
  }

  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.setPort(OTA_PORT);

  ArduinoOTA.onStart([]() {
  otaInProgressFlag = true;
    String type = ArduinoOTA.getCommand() == U_FLASH ? "sketch" : "filesystem";
    Serial.println("Start updating " + type);

#if USE_TRADITIONAL_LEDS
    for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
      digitalWrite(LED_PINS[i], HIGH);
    }
#endif
#if NUM_LEDS > 0
    for (int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Purple;
    }
    FastLED.show();
#endif
  });

  ArduinoOTA.onEnd([]() {
    Serial.println("\nEnd");
  otaInProgressFlag = false;

#if USE_TRADITIONAL_LEDS
    for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
      digitalWrite(LED_PINS[i], HIGH);
    }
#endif
#if NUM_LEDS > 0
    for (int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::White;
    }
    FastLED.show();
#endif
  });

  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
    int percentage = progress / (total / 100);

#if USE_TRADITIONAL_LEDS
    if (percentage % 10 == 0) {
      for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], !digitalRead(LED_PINS[i]));
      }
    }
#endif
#if NUM_LEDS > 0
    int brightness = map(percentage, 0, 100, 10, 255);
    for (int i = 0; i < NUM_LEDS; i++) {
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

  otaInProgressFlag = false;

#if USE_TRADITIONAL_LEDS
    for (int flash = 0; flash < 10; flash++) {
      for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], HIGH);
      }
      delay(100);
      for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
        digitalWrite(LED_PINS[i], LOW);
      }
      delay(100);
    }
#endif
#if NUM_LEDS > 0
    for (int i = 0; i < NUM_LEDS; i++) {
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

void handleOTA() {
  if (wifiConnected) {
    ArduinoOTA.handle();
  }
}

bool otaInProgress() {
  return otaInProgressFlag;
}

void setOtaInProgress(bool value) {
  otaInProgressFlag = value;
}
#endif

#if OTA_ENABLED
void checkWiFiEnableSequence() {
  if (millis() - bootTime > WIFI_ENABLE_WINDOW) {
    if (!wifiSetupCompleteFlag) {
      wifiSetupCompleteFlag = true;
      Serial.println("WiFi enable window closed");
    }
    return;
  }

  static unsigned long buttonPressStart = 0;
  static bool buttonWasPressed = false;

  bool buttonPressed = (buttons[0] != nullptr && buttons[0]->getButtonState() == Button::Pressed);

  if (buttonPressed && !buttonWasPressed) {
    buttonPressStart = millis();
    buttonWasPressed = true;
  } else if (!buttonPressed && buttonWasPressed) {
    buttonWasPressed = false;
  } else if (buttonPressed && buttonWasPressed) {
    if (millis() - buttonPressStart >= WIFI_ENABLE_HOLD_TIME && !wifiEnabled) {
      wifiEnabled = true;
  wifiSetupCompleteFlag = true;
      Serial.println("WiFi enable sequence detected (button held)!");

      for (int flash = 0; flash < 3; flash++) {
#if USE_TRADITIONAL_LEDS
        for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
          digitalWrite(LED_PINS[i], HIGH);
        }
        delay(200);
        for (int i = 0; i < NUM_TRADITIONAL_LEDS; i++) {
          digitalWrite(LED_PINS[i], LOW);
        }
        delay(200);
#else
        for (int i = 0; i < NUM_LEDS; i++) {
          leds[i] = CRGB::Cyan;
        }
        FastLED.show();
        delay(200);
        for (int i = 0; i < NUM_LEDS; i++) {
          leds[i] = runtime_led_color_off;
        }
        FastLED.show();
        delay(200);
#endif
      }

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
