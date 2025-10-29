#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include "config.h"

#if OTA_ENABLED || WEB_CONFIG_ENABLED
#include <WiFi.h>
#include <DNSServer.h>
#include <Arduino.h>
#endif

#if OTA_ENABLED
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#endif

#if OTA_ENABLED || WEB_CONFIG_ENABLED
String getSavedSSID();
String getSavedPassword();

void loadWiFiCredentials();
void saveWiFiCredentials(const String &ssid, const String &password);

void initializeWiFi();
bool wifiIsConnected();
bool wifiInAPMode();
void wifiProcessDNS();

DNSServer &wifiDnsServer();
#endif

#if OTA_ENABLED
void initializeOTA();
void handleOTA();
bool otaInProgress();
void setOtaInProgress(bool value);
#endif

#endif
