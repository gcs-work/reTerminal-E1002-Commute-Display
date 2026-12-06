#pragma once

#include <Arduino.h>

struct AppConfig {
    char ssid[64] = "";
    char password[64] = "";
    char district[32] = "將軍澳";
    char jtisLoc[8] = "N11";
    bool configured = false;
};

void loadAppConfig(AppConfig& cfg);
void saveAppConfig(const AppConfig& cfg);

// Starts SoftAP + DNS Captive Portal ("E1002-Setup") until saved or timeout (5 min).
// Returns true if user saved new config (caller should reboot or reconnect).
bool runWifiSetupPortal(AppConfig& cfg, uint32_t timeoutMs = 300000);
