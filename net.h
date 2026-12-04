#pragma once
// Wi-Fi: station mode with automatic reconnect, falling back to a setup
// hotspot (with captive portal) when the saved network can't be reached.
//
// v4.1 power modes (Settings > Power > Wi-Fi):
//   Smart   - the radio is OFF unless something needs it: the clock sync after
//             boot and every few hours, the web app (5 min after the last
//             request), the "Web app" screen, voice notes waiting for upload,
//             or a manual "Wi-Fi on for 15 min".
//   Always  - v4 behaviour: always connected (about 3x shorter battery life).
//   Manual  - only the "Web app" screen and the manual 15-minute switch.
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

// v4.1 power control
void request(uint32_t seconds, bool interactive = true);   // keep the radio on at least this long
void keepAlive();                 // web app activity: stay on for another 5 minutes
bool radioOn();                   // false = Wi-Fi fully off (light sleep allowed)
uint32_t onForSec();              // seconds left before Smart/Manual turns the radio off (0 = no limit / off)
void applyMode();                 // settings.wifiMode / power saver changed

}  // namespace net
