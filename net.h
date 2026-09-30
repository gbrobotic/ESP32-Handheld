#pragma once
// Wi-Fi: station mode with automatic reconnect, falling back to a setup
// hotspot (with captive portal) when the saved network can't be reached.
#include <stdint.h>

namespace net {

enum Mode : uint8_t { OFF, CONNECTING, ONLINE, SETUP_AP };

void begin();
void update();

Mode mode();
bool online();                    // connected to a Wi-Fi network
bool webReady();                  // dashboard reachable (online or hotspot)
const char* ip();
const char* ssid();               // network we are connected / connecting to
const char* apName();
const char* apPass();
const char* hostname();
int  rssi();
int  signalBars();                // 0..4
uint8_t apClients();

void setCredentials(const char* ssid, const char* pass);   // saves + reconnects
void startSetupAP();

}  // namespace net
