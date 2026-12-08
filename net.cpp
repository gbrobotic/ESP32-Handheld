#ifndef HH_SIM
#include "net.h"
#include "config.h"
#include "settings.h"
#include "events.h"
#include "notes.h"
#include "transcribe.h"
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

// ---- v4.1 power control ----------------------------------------------------
const uint32_t WEB_KEEPALIVE_MS   = 5UL * 60 * 1000;        // web app: stay on 5 min after the last request
const uint32_t SYNC_EVERY_MS      = 6UL * 60 * 60 * 1000;   // Smart: clock sync every 6 h
const uint32_t SYNC_RETRY_MS      = 30UL * 60 * 1000;       // ...or 30 min after a failed try
const uint32_t SYNC_HOLD_MS       = 20000;                  // stay online this long for NTP
const uint32_t UPLOAD_RETRY_MS    = 15UL * 60 * 1000;       // voice notes waiting: try every 15 min
uint32_t leaseUntil      = 0;          // millis(); radio wanted until then
bool     leaseActive     = false;
bool     leaseInteractive = false;     // a person is waiting: on failure open the setup hotspot
bool     syncLease       = false;      // background clock sync
uint32_t lastSyncTry     = 0;
bool     syncedOnce      = false;
uint32_t lastUploadTry   = 0;
bool     radio           = false;

bool timeLeft(uint32_t until) { return (int32_t)(until - millis()) > 0; }

void setMode(net::Mode m)
{
    mode_ = m;
    modeSince = millis();
    events::changed();
}

void txPower()
{
#ifdef WIFI_TX_POWER
    WiFi.setTxPower(WIFI_TX_POWER);           // v4.1.1: lower current peaks for a small battery
#endif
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

namespace {
void radioOff()
{
    if (!radio) return;
    if (dnsOn) { dns.stop(); dnsOn = false; }
    if (mdnsOn) { MDNS.end(); mdnsOn = false; }
    WiFi.softAPdisconnect(true);
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    radio = false;
    apStopAt = 0;
    retrying = false;
    setMode(OFF);
    Serial.println("[wifi] radio off (power saving)");
}

void radioOnSta()
{
    if (radio && mode_ != OFF) return;
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(true);                      // modem sleep between beacons
    txPower();
    radio = true;
    if (settings.wifiSsid[0]) {
        beginSta();
        setMode(CONNECTING);
    } else {
        startSetupAP();
    }
}

bool wanted()
{
    cfg::WifiMode m = cfg::wifiMode();
    if (m == cfg::WIFI_ALWAYS) return true;
    if (!settings.wifiSsid[0] && m == cfg::WIFI_SMART) return true;     // not set up yet: keep the setup hotspot
    if (leaseActive && timeLeft(leaseUntil)) return true;
    leaseActive = false;
    leaseInteractive = false;
    syncLease = false;
    return false;
}
}  // namespace

void request(uint32_t seconds, bool interactive)
{
    uint32_t until = millis() + seconds * 1000UL;
    if (!leaseActive || (int32_t)(until - leaseUntil) > 0) leaseUntil = until;
    leaseActive = true;
    if (interactive) { leaseInteractive = true; syncLease = false; }
}

void keepAlive() { request(WEB_KEEPALIVE_MS / 1000, true); }

bool radioOn() { return radio; }

uint32_t onForSec()
{
    if (!radio || cfg::wifiMode() == cfg::WIFI_ALWAYS || !leaseActive) return 0;
    int32_t left = (int32_t)(leaseUntil - millis());
    return left > 0 ? (uint32_t)left / 1000 : 0;
}

void applyMode()
{
    if (cfg::wifiMode() == cfg::WIFI_ALWAYS) radioOnSta();
    events::changed();
}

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
    WiFi.mode(WIFI_STA);                      // brings up the network stack (the web server needs it)
    WiFi.setAutoReconnect(true);
    radio = true;
    setMode(OFF);

    cfg::WifiMode m = cfg::wifiMode();
    if (m == cfg::WIFI_ALWAYS || (m == cfg::WIFI_SMART && !settings.wifiSsid[0])) {
        radio = false;
        radioOnSta();                         // no network saved yet: opens the setup hotspot
    } else if (m == cfg::WIFI_SMART && settings.wifiSsid[0]) {
        // set the clock once after boot (the RTC keeps it through deep sleep)
        request(45, false);
        syncLease = true;
        lastSyncTry = millis();
        radio = false;
        radioOnSta();
    } else {
        radioOff();
        radio = false;
        setMode(OFF);
    }
}

void startSetupAP()
{
    WiFi.disconnect(false);
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(apSsid, apPw);
    txPower();
    delay(100);
    radio = true;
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
    cfg::WifiMode wm = cfg::wifiMode();

    // ---- Smart: decide when the radio is needed ---------------------------------
    if (wm == cfg::WIFI_SMART && settings.wifiSsid[0] && !radio) {
        uint32_t every = syncedOnce ? SYNC_EVERY_MS : SYNC_RETRY_MS;
        if (now - lastSyncTry > every) {
            lastSyncTry = now;
            request(45, false);
            syncLease = true;
        }
        if (notes::pendingCount() > 0 && transcribe::configured() && now - lastUploadTry > UPLOAD_RETRY_MS) {
            lastUploadTry = now;
            request(120, false);
        }
    }
    if (wm != cfg::WIFI_ALWAYS && radio && notes::pendingCount() > 0 && transcribe::busy()) {
        request(30, false);                                  // finish an upload that is under way
    }

    bool want = wanted();
    if (want && !radio) radioOnSta();
    if (!want && radio) {
        bool phoneOnHotspot = mode_ == SETUP_AP && WiFi.softAPgetStationNum() > 0;
        if (!phoneOnHotspot) { radioOff(); return; }
    }
    if (!radio) return;

    bool connected = WiFi.status() == WL_CONNECTED;

    switch (mode_) {
    case CONNECTING:
        if (connected) {
            onConnected();
            syncedOnce = true;
            if (syncLease && !leaseInteractive) {            // background sync: just long enough for NTP
                leaseUntil = now + SYNC_HOLD_MS;
            }
        } else if (now - modeSince > CONNECT_TIMEOUT_MS) {
            if (wm == cfg::WIFI_ALWAYS || leaseInteractive) {
                Serial.println("[wifi] could not connect, starting setup hotspot");
                startSetupAP();
            } else {
                Serial.println("[wifi] background connect failed, trying again later");
                leaseActive = false;
                radioOff();
            }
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
    request(WEB_KEEPALIVE_MS / 1000, true);
    if (!radio) { radioOnSta(); return; }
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
