// secrets.h - edit these values. Do NOT commit this file to GitHub.
// (add "secrets.h" to your .gitignore)
#pragma once

// ESP32 supports 2.4 GHz WiFi only (not 5 GHz, and not eduroam-style enterprise networks).
// A phone hotspot (set to 2.4 GHz / "maximize compatibility") works well.
#define WIFI_SSID     "Username"
#define WIFI_PASSWORD "Password"
// Address of the computer running the MQTT broker (see SETUP.md).
// It must be on the SAME WiFi network as the ESP32.
#define MQTT_HOST "IP"
#define MQTT_PORT your port

#define HMAC_KEY "Your Key"

#define MQTT_USER "Username"
#define MQTT_PASS "Your Password"


const char CA_CERT[] = "Insert Your cert"
