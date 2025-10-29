#include <Arduino.h>
#include <WiFi.h>
#include "web_config.h"
#include "wifi_manager.h"
#include "runtime_state.h"
#include "midi_controls.h"

#if WEB_CONFIG_ENABLED

static void handleWiFiSetup();
static void handleRoot();
static void handleSave();
static void handleReset();
#if BANK_ENABLED
static void handleBank();
static void handleSaveBank();
#endif

WebServer webServer(WEB_SERVER_PORT);

static String colorToHex(const CRGB &color) {
  char buffer[7];
  snprintf(buffer, sizeof(buffer), "%02X%02X%02X", color.r, color.g, color.b);
  return String(buffer);
}

static void sendRedirect(const String &url) {
  webServer.sendHeader("Location", url);
  webServer.send(302, "text/plain", "");
}

static void showMessagePage(const String &title, const String &body, const String &redirect = String()) {
  String metaRefresh;
  if (redirect.length() > 0) {
    metaRefresh = "<meta http-equiv=\"refresh\" content=\"3;url=" + redirect + "\">";
  }

  String html = "<!DOCTYPE html><html><head><title>" + title + "</title>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += metaRefresh;
  html += "<style>body{font-family:Arial;margin:20px;background:#f0f0f0;text-align:center;}";
  html += ".container{max-width:600px;margin:0 auto;background:white;padding:40px;border-radius:10px;}";
  html += ".message{background:#d4edda;color:#155724;padding:20px;border-radius:5px;margin:20px 0;}";
  html += "a.button{display:inline-block;margin-top:20px;padding:10px 20px;background:#4CAF50;color:white;border-radius:5px;text-decoration:none;}";
  html += "</style></head><body><div class='container'><h1>" + title + "</h1><div class='message'>" + body + "</div>";
  if (redirect.length() > 0) {
    html += "<p>You will be redirected shortly...</p><a class='button' href='" + redirect + "'>Continue</a>";
  }
  html += "</div></body></html>";

  webServer.send(200, "text/html", html);
}

static void handleWiFiSetup() {
  if (webServer.method() == HTTP_POST) {
    String ssid = webServer.arg("ssid");
    String password = webServer.arg("password");

    if (ssid.length() > 0) {
      saveWiFiCredentials(ssid, password);

      String html = "<!DOCTYPE html><html><head>";
      html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
      html += "<style>body{font-family:Arial;margin:20px;text-align:center;}";
      html += ".success{background:#d4edda;padding:20px;border-radius:5px;color:#155724;margin:20px auto;max-width:600px;}</style>";
      html += "</head><body><div class='success'>";
      html += "<h2>✓ WiFi Credentials Saved!</h2>";
      html += "<p>Device will now restart and connect to: <strong>" + ssid + "</strong></p>";
      html += "<p>After restart, access the configurator at:</p>";
      html += "<p><strong>http://" + String(OTA_HOSTNAME) + ".local</strong></p>";
      html += "<p>or find the IP address in your router's device list</p>";
      html += "</div></body></html>";
      webServer.send(200, "text/html", html);

      delay(2000);
      ESP.restart();
      return;
    }
  }

  String html = "<!DOCTYPE html><html><head>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<style>body{font-family:Arial;margin:20px;} .container{max-width:600px;margin:0 auto;background:white;padding:30px;border-radius:10px;box-shadow:0 2px 10px rgba(0,0,0,0.1);} ";
  html += "h1{color:#333;text-align:center;} .info{background:#e7f3ff;padding:15px;border-radius:5px;margin:20px 0;} ";
  html += "label{display:block;margin:15px 0 5px;font-weight:bold;} input{width:100%;padding:10px;border:1px solid #ddd;border-radius:5px;box-sizing:border-box;font-size:16px;} ";
  html += "button{background:#28a745;color:white;padding:12px 30px;border:none;border-radius:5px;cursor:pointer;font-size:16px;width:100%;margin-top:20px;} ";
  html += "button:hover{background:#218838;} .network{background:#f8f9fa;padding:10px;margin:5px 0;border-radius:5px;cursor:pointer;border:2px solid #ddd;} ";
  html += ".network:hover{border-color:#007bff;background:#e7f3ff;}</style>";
  html += "<script>function selectNetwork(ssid){document.getElementById('ssid').value=ssid;document.getElementById('password').focus();}</script>";
  html += "</head><body><div class='container'>";
  html += "<h1>🌐 WiFi Setup</h1>";
  html += "<div class='info'><strong>First Time Setup</strong><br>Select your WiFi network and enter the password.</div>";

  html += "<h3>Available Networks:</h3>";
  int n = WiFi.scanNetworks();
  if (n > 0) {
    for (int i = 0; i < n && i < 10; i++) {
      String ssid = WiFi.SSID(i);
      int rssi = WiFi.RSSI(i);
      String security = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? "🔓" : "🔒";
      html += "<div class='network' onclick=\"selectNetwork('" + ssid + "')\">";
      html += security + " <strong>" + ssid + "</strong> (" + String(rssi) + " dBm)</div>";
    }
  } else {
    html += "<p>No networks found. Make sure WiFi is enabled.</p>";
  }

  html += "<form method='POST'>";
  html += "<label>WiFi Network (SSID):</label>";
  html += "<input type='text' name='ssid' id='ssid' placeholder='Enter network name' required>";
  html += "<label>Password:</label>";
  html += "<input type='password' name='password' id='password' placeholder='Enter password'>";
  html += "<button type='submit'>Connect</button>";
  html += "</form></div></body></html>";

  webServer.send(200, "text/html", html);
}

static void handleRoot() {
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
            <strong>Access this page at:</strong> http://)" + String(OTA_HOSTNAME) + R"(.local<br>
            <strong>IP Address:</strong> )" + WiFi.localIP().toString() + R"(<br>
            <strong>WiFi Network:</strong> )" + getSavedSSID() + R"(<br>
            <button type="button" class="button" onclick="location.href='/wifisetup'" style="background:#007bff;margin-top:10px;">Change WiFi Network</button>
        </div>
        <form action="/save" method="POST">
            <div class="section">
                <h2>Button MIDI Notes</h2>
                <p>Set MIDI note numbers (0-127) for each button:</p>
)";

  for (int i = 0; i < NUM_BUTTONS; i++) {
    html += "<div class=\"control-group\">";
    html += "<label>Button " + String(i + 1) + ":</label>";
    html += "<input type=\"number\" name=\"btn" + String(i) + "\" value=\"" + String(runtime_button_notes[i]) + "\" min=\"0\" max=\"127\">";
    html += "<span style=\"margin-left: 10px; color: #666;\">Current: " + String(runtime_button_notes[i]) + "</span>";
    html += "</div>";
  }

  html += R"(
            </div>
            <div class="section">
                <h2>Potentiometer Configuration</h2>
                <p>Configure each potentiometer as CC (Control Change) or Pitch Bend:</p>
)";

  for (int i = 0; i < NUM_POTS; i++) {
    html += "<div class=\"control-group\">";
    html += "<label>Pot " + String(i + 1) + ":</label>";
    html += "<select name=\"pottype" + String(i) + "\" style=\"padding: 5px; border: 1px solid #ccc; border-radius: 3px; width: 120px; margin-right: 10px;\">";
    html += "<option value=\"0\"" + String(runtime_pot_types[i] == 0 ? " selected" : "") + ">CC Control</option>";
    html += "<option value=\"1\"" + String(runtime_pot_types[i] == 1 ? " selected" : "") + ">Pitch Bend</option>";
    html += "</select>";
    String ccDisplay = runtime_pot_types[i] == 0 ? "" : " style=\"display:none;\"";
    html += "<input type=\"number\" name=\"pot" + String(i) + "\" value=\"" + String(runtime_pot_cc_numbers[i]) + "\" min=\"0\" max=\"127\"" + ccDisplay + " id=\"potcc" + String(i) + "\">";
    html += "<label style=\"margin-left: 15px;\"><input type=\"checkbox\" name=\"potinvert" + String(i) + "\" value=\"1\"" + String(runtime_pot_inverted[i] ? " checked" : "") + "> Inverted</label>";
    if (runtime_pot_types[i] == 0) {
      html += "<span style=\"margin-left: 10px; color: #666;\">CC: " + String(runtime_pot_cc_numbers[i]) + "</span>";
    } else {
      html += "<span style=\"margin-left: 10px; color: #666;\">Pitch Bend</span>";
    }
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
  for (int i = 0; i < NUM_BUTTONS; i++) {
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
                </p>
)";
  for (int bank = 0; bank < NUM_BANKS; bank++) {
    html += "                <div class=\"control-group\">\n";
    html += "                    <label>Bank " + String(bank + 1) + ":</label>\n";
    html += "                    <button type=\"button\" class=\"button\" onclick=\"location.href='/bank?b=" + String(bank) + "'\">Configure Bank " + String(bank + 1) + "</button>\n";
    if (bank == currentBank) {
      html += "                    <span style=\"margin-left: 10px; color: #4CAF50; font-weight: bold;\"> ACTIVE</span>\n";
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
                    <input type="color" name="colorOn" value="#)" + colorToHex(runtime_led_color_on) + R"(" style="width: 80px; height: 40px;">
                    <span style="margin-left: 10px; color: #666;">Current color when buttons are pressed</span>
                </div>
                <div class="control-group">
                    <label>Button Released:</label>
                    <input type="color" name="colorOff" value="#)" + colorToHex(runtime_led_color_off) + R"(" style="width: 80px; height: 40px;">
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

static void handleSave() {
  for (int i = 0; i < NUM_BUTTONS; i++) {
    String paramName = "btn" + String(i);
    if (webServer.hasArg(paramName)) {
      int note = webServer.arg(paramName).toInt();
      if (note >= 0 && note <= 127) {
        runtime_button_notes[i] = note;
      }
    }
  }

  for (int i = 0; i < NUM_POTS; i++) {
    String paramName = "pottype" + String(i);
    if (webServer.hasArg(paramName)) {
      int type = webServer.arg(paramName).toInt();
      if (type == 0 || type == 1) {
        runtime_pot_types[i] = type;
      }
    }
  }

  for (int i = 0; i < NUM_POTS; i++) {
    String paramName = "pot" + String(i);
    if (webServer.hasArg(paramName)) {
      int cc = webServer.arg(paramName).toInt();
      if (cc >= 0 && cc <= 127) {
        runtime_pot_cc_numbers[i] = cc;
      }
    }
  }

  for (int i = 0; i < NUM_POTS; i++) {
    String paramName = "potinvert" + String(i);
    runtime_pot_inverted[i] = webServer.hasArg(paramName);
  }

  if (webServer.hasArg("channel")) {
    int channel = webServer.arg("channel").toInt();
    if (channel >= 1 && channel <= 16) {
      runtime_midi_channel = channel;
    }
  }

#if BANK_ENABLED
  bankingEnabled = webServer.hasArg("bankEnabled");
  if (webServer.hasArg("bankBtn")) {
    int btn = webServer.arg("bankBtn").toInt();
    if (btn >= -1 && btn < NUM_BUTTONS) {
      bankButton = btn;
    }
  }
#endif

  if (webServer.hasArg("colorOn")) {
    String colorStr = webServer.arg("colorOn");
    if (colorStr.startsWith("#")) {
      colorStr = colorStr.substring(1);
    }
    long colorValue = strtol(colorStr.c_str(), nullptr, 16);
    runtime_led_color_on = CRGB((colorValue >> 16) & 0xFF, (colorValue >> 8) & 0xFF, colorValue & 0xFF);
  }

  if (webServer.hasArg("colorOff")) {
    String colorStr = webServer.arg("colorOff");
    if (colorStr.startsWith("#")) {
      colorStr = colorStr.substring(1);
    }
    long colorValue = strtol(colorStr.c_str(), nullptr, 16);
    runtime_led_color_off = CRGB((colorValue >> 16) & 0xFF, (colorValue >> 8) & 0xFF, colorValue & 0xFF);
  }

  saveConfigToEEPROM();
  reinitializeMIDIControls();
  showMessagePage("Configuration Saved", "Your MIDI controller settings have been updated successfully!", "/");
}

static void handleReset() {
  for (int i = 0; i < NUM_BUTTONS; i++) {
    runtime_button_notes[i] = BUTTON_NOTES[i];
  }
  for (int i = 0; i < NUM_POTS; i++) {
    runtime_pot_cc_numbers[i] = POT_CC_NUMBERS[i];
    runtime_pot_types[i] = POT_TYPES[i];
  }
  runtime_midi_channel = MIDI_CHANNEL;
  runtime_led_color_on = LED_COLOR_ON;
  runtime_led_color_off = LED_COLOR_OFF;

  saveConfigToEEPROM();
  reinitializeMIDIControls();

  sendRedirect("/");
}

#if BANK_ENABLED
static void handleBank() {
  if (!webServer.hasArg("b")) {
    webServer.send(400, "text/plain", "Bank parameter missing");
    return;
  }

  int bank = webServer.arg("b").toInt();
  if (bank < 0 || bank >= NUM_BANKS) {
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

  for (int i = 0; i < NUM_BUTTONS; i++) {
    html += "<div class=\"control-group\"><label>Button " + String(i + 1) + ":</label>";
    html += "<input type=\"number\" name=\"btn" + String(i) + "\" value=\"" + String(bank_button_notes[bank][i]) + "\" min=\"0\" max=\"127\">";
    if (i == bankButton) {
      html += "<span style=\"margin-left: 10px; color: #ff9800; font-weight: bold;\">★ Bank Button</span>";
    }
    html += "</div>";
  }

  html += R"(
            </div>
            <div class="section">
                <h2>Potentiometer Configuration</h2>
)";

  for (int i = 0; i < NUM_POTS; i++) {
    html += "<div class=\"control-group\"><label>Pot " + String(i + 1) + ":</label>";
    html += "<select name=\"pottype" + String(i) + "\" style=\"width: 120px; margin-right: 10px;\">";
    html += "<option value=\"0\"" + String(bank_pot_types[bank][i] == 0 ? " selected" : "") + ">CC Control</option>";
    html += "<option value=\"1\"" + String(bank_pot_types[bank][i] == 1 ? " selected" : "") + ">Pitch Bend</option>";
    html += "</select>";
    html += "<input type=\"number\" name=\"pot" + String(i) + "\" value=\"" + String(bank_pot_cc_numbers[bank][i]) + "\" min=\"0\" max=\"127\">";
    html += "<label style=\"margin-left: 15px;\"><input type=\"checkbox\" name=\"potinvert" + String(i) + "\" value=\"1\"" + String(bank_pot_inverted[bank][i] ? " checked" : "") + "> Inverted</label>";
    html += "</div>";
  }

  html += R"(
            </div>
            <div style="text-align: center; margin: 20px 0;">
                <button type="submit" class="button">Save Bank Configuration</button>
                <button type="button" class="button" onclick="location.href='/'">Back to Main Config</button>
            </div>
        </form>
    </div>
</body>
</html>
)";

  webServer.send(200, "text/html", html);
}

static void handleSaveBank() {
  if (!webServer.hasArg("bank")) {
    webServer.send(400, "text/plain", "Bank parameter missing");
    return;
  }

  int bank = webServer.arg("bank").toInt();
  if (bank < 0 || bank >= NUM_BANKS) {
    webServer.send(400, "text/plain", "Invalid bank number");
    return;
  }

  for (int i = 0; i < NUM_BUTTONS; i++) {
    String paramName = "btn" + String(i);
    if (webServer.hasArg(paramName)) {
      int note = webServer.arg(paramName).toInt();
      if (note >= 0 && note <= 127) {
        bank_button_notes[bank][i] = note;
      }
    }
  }

  for (int i = 0; i < NUM_POTS; i++) {
    String typeParam = "pottype" + String(i);
    if (webServer.hasArg(typeParam)) {
      int type = webServer.arg(typeParam).toInt();
      if (type == 0 || type == 1) {
        bank_pot_types[bank][i] = type;
      }
    }

    String ccParam = "pot" + String(i);
    if (webServer.hasArg(ccParam)) {
      int cc = webServer.arg(ccParam).toInt();
      if (cc >= 0 && cc <= 127) {
        bank_pot_cc_numbers[bank][i] = cc;
      }
    }

    String invertParam = "potinvert" + String(i);
    bank_pot_inverted[bank][i] = webServer.hasArg(invertParam);
  }

  saveConfigToEEPROM();

  if (bank == currentBank && bankingEnabled) {
    switchToBank(bank);
  }

  showMessagePage("Bank Saved", "Bank configuration has been updated successfully!", "/");
}
#endif

void initializeWebServer() {
  if (wifiInAPMode()) {
    webServer.on("/", handleWiFiSetup);
    webServer.onNotFound(handleWiFiSetup);
  } else {
    webServer.on("/", handleRoot);
    webServer.on("/save", HTTP_POST, handleSave);
    webServer.on("/reset", handleReset);
    webServer.on("/wifisetup", handleWiFiSetup);
#if BANK_ENABLED
    webServer.on("/bank", handleBank);
    webServer.on("/saveBank", HTTP_POST, handleSaveBank);
#endif
  }

  webServer.begin();
  Serial.println("Web server started on port " + String(WEB_SERVER_PORT));

  if (wifiInAPMode()) {
    Serial.println("WiFi Setup Mode - Connect to AP and visit http://192.168.4.1");
  } else {
    Serial.println("Access at: http://" + String(OTA_HOSTNAME) + ".local");
    Serial.println("or http://" + WiFi.localIP().toString());
  }
}

void handleWebServerClient() {
  webServer.handleClient();
}

WebServer &webServerInstance() {
  return webServer;
}

#endif
