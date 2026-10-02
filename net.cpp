#ifndef HH_SIM
#include "net.h"
#include "config.h"
#include "settings.h"
#include "events.h"
#include <Arduino.h>
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <string.h>

namespace {

const uint32_t CONNECT_TIMEOUT_MS = 20000;   // then open the setup hotspot
const uint32_t RETRY_EVERY_MS     = 90000;   // retry the saved network while in setup mode
const uint32_t RETRY_WINDOW_MS    = 15000;

net::Mode   mode_      = net::OFF;
uint32_t    modeSince  = 0;
uint32_t    lastRetry  = 0;
bool        retrying   = false;
uint32_t    apStopAt   = 0;
bool        mdnsOn     = false;
DNSServer   dns;
bool        dnsOn      = false;
char        apSsid[32] = "";
char        apPw[20]   = "";
char        ipBuf[20]  = "0.0.0.0";

void setMode(net::Mode m)
{
    mode_ = m;
    modeSince = millis();
    events::changed();
}

void startMdns()
{
    if (mdnsOn) MDNS.end();
    mdnsOn = MDNS.begin(MDNS_NAME);
    if (mdnsOn) MDNS.addService("http", "tcp", 80);
}

void stopAp()
{
    if (dnsOn) { dns.stop(); dnsOn = false; }
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    apStopAt = 0;
}

void beginSta()
{
    WiFi.begin(settings.wifiSsid, settings.wifiPass);
}

void onConnected()
{
    bool fromAp = mode_ == net::SETUP_AP;
    setMode(net::ONLINE);
    retrying = false;
    startMdns();
    Serial.printf("[wifi] connected to %s, IP %s\n", settings.wifiSsid, WiFi.localIP().toString().c_str());
    if (fromAp) {
        // keep the hotspot up for a minute so the phone can see the result
        apStopAt = WiFi.softAPgetStationNum() > 0 ? millis() + 60000 : millis() + 1000;
    }
}

}  // namespace

namespace net {

void begin()
{
    uint64_t mac = ESP.getEfuseMac();
    snprintf(apSsid, sizeof(apSsid), "%s-%02X%02X", SETUP_AP_PREFIX,
             (unsigned)((mac >> 32) & 0xFF), (unsigned)((mac >> 40) & 0xFF));
    if (strlen(SETUP_AP_PASS) >= 8) {
        snprintf(apPw, sizeof(apPw), "%s", SETUP_AP_PASS);
    } else {
        uint32_t h = (uint32_t)(mac ^ (mac >> 29)) * 2654435761u;   // per-device password
        snprintf(apPw, sizeof(apPw), "%08lu", (unsigned long)(h % 100000000UL));
    }
    WiFi.persistent(false);
    WiFi.setHostname(MDNS_NAME);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    if (settings.wifiSsid[0]) {
        beginSta();
        setMode(CONNECTING);
    } else {
        startSetupAP();
    }
}

void startSetupAP()
{
    WiFi.disconnect(false);
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(apSsid, apPw);
    delay(100);
    dnsOn = dns.start(53, "*", WiFi.softAPIP());
    startMdns();
    lastRetry = millis();
    retrying = false;
    apStopAt = 0;
    setMode(SETUP_AP);
    Serial.printf("[wifi] setup hotspot '%s' (password '%s') at %s\n", apSsid, apPw,
                  WiFi.softAPIP().toString().c_str());
}

void update()
{
    uint32_t now = millis();
    bool connected = WiFi.status() == WL_CONNECTED;

    switch (mode_) {
    case CONNECTING:
        if (connected) onConnected();
        else if (now - modeSince > CONNECT_TIMEOUT_MS) {
            Serial.println("[wifi] could not connect, starting setup hotspot");
            startSetupAP();
        }
        break;

    case ONLINE:
        if (!connected) {
            Serial.println("[wifi] connection lost, reconnecting");
            setMode(CONNECTING);
            WiFi.reconnect();
        }
        if (apStopAt && (int32_t)(now - apStopAt) >= 0) stopAp();
        break;

    case SETUP_AP:
        if (dnsOn) dns.processNextRequest();
        if (connected) { onConnected(); break; }
        if (!settings.wifiSsid[0]) break;
        if (!retrying && now - lastRetry > RETRY_EVERY_MS && WiFi.softAPgetStationNum() == 0) {
            retrying = true;
            lastRetry = now;
            beginSta();
        } else if (retrying && now - lastRetry > RETRY_WINDOW_MS) {
            retrying = false;
            lastRetry = now;
            WiFi.disconnect(false);      // stop scanning so the hotspot stays stable
        }
        break;

    default:
        break;
    }
}

Mode mode() { return mode_; }
bool online() { return mode_ == ONLINE; }
bool webReady() { return mode_ == ONLINE || mode_ == SETUP_AP; }

const char* ip()
{
    IPAddress a = mode_ == SETUP_AP ? WiFi.softAPIP() : WiFi.localIP();
    snprintf(ipBuf, sizeof(ipBuf), "%u.%u.%u.%u", a[0], a[1], a[2], a[3]);
    return ipBuf;
}

const char* ssid() { return settings.wifiSsid; }
const char* apName() { return apSsid; }
const char* apPass() { return apPw; }
const char* hostname() { return MDNS_NAME; }
int rssi() { return mode_ == ONLINE ? WiFi.RSSI() : 0; }

int signalBars()
{
    int r = rssi();
    if (r == 0) return 0;
    return r >= -55 ? 4 : r >= -65 ? 3 : r >= -75 ? 2 : r >= -85 ? 1 : 0;
}

uint8_t apClients() { return mode_ == SETUP_AP || apStopAt ? WiFi.softAPgetStationNum() : 0; }

void setCredentials(const char* s, const char* p)
{
    if (s != settings.wifiSsid) {
        strncpy(settings.wifiSsid, s ? s : "", sizeof(settings.wifiSsid) - 1);
        settings.wifiSsid[sizeof(settings.wifiSsid) - 1] = 0;
    }
    if (p != settings.wifiPass) {
        strncpy(settings.wifiPass, p ? p : "", sizeof(settings.wifiPass) - 1);
        settings.wifiPass[sizeof(settings.wifiPass) - 1] = 0;
    }
    cfg::save();
    if (!settings.wifiSsid[0]) { startSetupAP(); return; }
    if (mode_ == SETUP_AP) {
        // keep the hotspot running while we try, so the phone stays connected
        WiFi.disconnect(false);
        beginSta();
        retrying = true;
        lastRetry = millis();
        return;
    }
    WiFi.disconnect(false);
    beginSta();
    setMode(CONNECTING);
}

}  // namespace net
#endif  // HH_SIM
