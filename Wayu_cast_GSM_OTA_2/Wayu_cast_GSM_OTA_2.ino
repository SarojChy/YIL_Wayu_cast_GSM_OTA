#include <Adafruit_Sensor.h>
#include <Adafruit_BMP085.h>
#include <DHT.h>
#include <SPI.h>
#include <Wire.h>
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <Updater.h>
#include <SoftwareSerial.h>
#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include "FS.h"
#include <DNSServer.h>

#define DHTPIN 13
#define DHTTYPE    DHT22
DHT dht(DHTPIN, DHTTYPE);
float p10, p25;
// ---------- BMP180 Setup (I2C on D3/D4) ----------
Adafruit_BMP085 bmp;  // D3 = GPIO0 (SDA), D4 = GPIO2 (SCL)

#define trig_pin 3
const byte DNS_PORT = 53;
DNSServer dnsServer;
AsyncWebServer server(80);;
// Search for parameter in HTTP POST request
const char* PARAM_INPUT_1 = "deviceID";
const unsigned long AP_TIMEOUT = 2 * 60 * 1000;
unsigned long apStartTime = 0;
bool apModeActive = false;
//Variables to save values from HTML form
String deviceID;
String ip;
String gateway;
bool restartPending = false;
unsigned long restartTime = 0;
// File paths to save input values permanently
const char* deviceIDPath = "/deviceID.txt";

#define MODEM_RX 14
#define MODEM_TX 12
#define MODEM_BAUD 19200
#define HTTP_FAIL_LIMIT 5
uint8_t httpFailCount = 0;

#define SDS_RX 4
#define SDS_TX 5
SoftwareSerial sdsSerial(SDS_RX, SDS_TX);

#define APN_NAME "ntnet"
String MainDomain = "http://opensensormap.dev.techcolab.org";
String postPath = "/api/v1/sensors/push-data/";
String HTTP_URL_POST  = MainDomain + postPath;
String HTTP_POST_CT = "application/json";
String OTA_CheckPath = "/api/v1/displays/firmware/?version_check=";
String checkFirmwareURL = MainDomain + OTA_CheckPath;

const char* WIFI_SSID     = "abcde";
const char* WIFI_PASSWORD = "88888888";
String WiFi_domain = "http://opensensormap.dev.techcolab.org";
String WiFi_checkFirmwareURL = WiFi_domain + OTA_CheckPath;

//const char device_iId[] = "d157c841-ebf1-4737-b969-70037a82e8a1";
bool connectionStatus = false;
unsigned long now = 0;
unsigned long loopMillis = 0;
const unsigned long LOOP_INTERVAL = 1000 * 60 * 5;
//const unsigned long LOOP_INTERVAL = 1000 * 60;

bool taskRunning = false;
bool firmwareCheckPending = false;
unsigned long lastFirmwareCheck = 0;
const unsigned long FIRMWARE_CHECK_INTERVAL = 1000 * 60 * 60;

bool useSSL = false;
SoftwareSerial modem(MODEM_RX, MODEM_TX); // RX, TX

String sendAT(const char *cmd, uint32_t timeout = 3000);
bool httpInit(bool useSSL);
const char* httpStatusText(int status);
bool httpParseAction(const String &resp, int &status, int &dataLen);
bool waitHTTPAction(int &status, int &dataLen, uint32_t timeout);
bool waitForModemBoot(uint32_t timeoutMs = 20000);

bool httpPost(const char* url,
              const char* body,
              const char* contentType,
              String& response,
              bool useSSL = false);

struct SensorData {
  float p25;
  float p10;
  float h;
  float t;
  float temp_bmp180;
  float pressr_bmp180;
  uint32_t runtimeSec;

  bool valid_pm;
  bool valid_dht;
  bool valid_bmp;
};
SensorData lastSample;  // shared between sample and send functions
bool hasSample = false; // flag to know if we already sampled

bool bmpOK = false;
bool httpSuscess = false;

//struct Version {
//  uint8_t major;
//  uint8_t minor;
//  uint8_t patch;
//};
enum OtaMode {
  OTA_WIFI,
  OTA_GSM
};

#define VERSION_FILE "/fw_version.txt"
#define VERSION_PATH "/fw_version_full.txt"

void setup() {
  Serial.begin(115200);
  delay(5000);
  initSPIFFS();
  //      writeFile(SPIFFS, VERSION_PATH, "0.0.0");
  checkFirmwareURL += readRawVersion();
  WiFi_checkFirmwareURL += readRawVersion();

  if (connectWiFi(10000)) {
    sendDataToServer();
  }
  stopWiFi();
  delay(2000);
  long detected = detectBaudRate();
  if (detected == 0) {
    LOG("ERROR: Could not detect modem baud. Check wiring/power.");
    delay(1000);
    ESP.restart();
  }
  LOG("Detected modem baud: ");
  LOGF("Detected modem baud: %ld", detected);

  if (detected != MODEM_BAUD) {

    LOGF("Modem not at target baud. Setting persistent baud to: % ld", MODEM_BAUD);
    bool changed = setModemBaudPersistent(detected, MODEM_BAUD);

    if (changed) {
      LOGF("Baud set to: % ld", MODEM_BAUD);
      LOG(" successfully. Rebooting ESP...");
      sendAT("AT + CRESET");
      delay(300);
      ESP.restart();
    } else {

      LOGF("ERROR: Failed to set modem baud to: % ld", MODEM_BAUD);
      modem.begin(detected);
      sendAT("AT + CRESET");
      ESP.restart();
    }

  } else {
    LOG("Modem already at target baud. Continuing...");
    modem.begin(MODEM_BAUD);
    delay(100);
  }

  modem.begin(MODEM_BAUD);
  Wire.begin(0, 2);
  dht.begin();
  sdsSerial.begin(9600);
  //  writeFile(SPIFFS, deviceIDPath, "d157c841-ebf1-4737-b969-70037a82e8a1");

  yield();
  deviceID = readFile(SPIFFS, deviceIDPath);
  yield();
  if (deviceID.length() == 0) {
    LOG("No device ID");
    AP_Mode();
    apModeActive = true;
    apStartTime = millis();
    yield();
    return;
  } else {
    LOG(deviceID);
    yield();
  }

  if (!bmp.begin()) {
    LOG(F("BMP180 not found. Check wiring!"));
    yield();
    delay(1000);
  }
  delay(2000);

  //   WAIT FOR GSM MODEM
  if (!waitForModemBoot()) {
    LOG(F("Modem failed to boot, entering AP mode"));
    sendAT("AT + CRESET");
    yield();
    delay(1000);
    ESP.restart();
    return;
  }
  sendAT("ATE0");   // disable command echo
  modem.println("ATE0");
  delay(2000);
  yield();

  // ---- SIM CHECK HERE ----
  if (!isSimPresent()) {
    LOG(F("SIM not detected, Starting AP mode"));
    apModeActive = true;
    apStartTime = millis();
    AP_Mode();   // start captive portal
    yield();
    return;      // STOP setup here, loop() will continue
  }
  LOG(F("SIM detected , Normal operation"));
  delay(500);
  httpInit(useSSL);


  if (!fetchHTTPResponse(checkFirmwareURL.c_str())) {
    //    LOG("not OK");/
    //    return;
  }
  LOG("Setup Finished");
  delay(1000);
  sampelData();
  sendTask();
  yield();
}

void loop() {
  unsigned long now = millis();
  if (apModeActive) {
    dnsServer.processNextRequest();
    yield();
  }
  // Data sending timer
  if (now - loopMillis >= LOOP_INTERVAL && !apModeActive) {
    loopMillis = now;
    bool success = false;
    // Sample once per interval
    if (!hasSample) {
      sampelData();
    }

    for (int attp = 1; attp <= HTTP_FAIL_LIMIT; attp++) {
      LOGF("[HTTP] Attempt % d / % d\n", attp, HTTP_FAIL_LIMIT);
      taskRunning = true;
      success = sendTask();
      if (success) {
        httpFailCount = 0;
        httpSuscess = true;
        break;
      } else {
        httpFailCount++;
        httpSuscess = false;
        LOGF("[HTTP] Fail count: % d / % d\n",
             httpFailCount, HTTP_FAIL_LIMIT);
      }
      delay(100);
      yield();
    }
    taskRunning = false;
    if (firmwareCheckPending) {
      firmwareCheckPending = false;
      lastFirmwareCheck = now;
      LOG("[OTA] Running deferred firmware check...");
      taskRunning = true;
      fetchHTTPResponse(checkFirmwareURL.c_str());
      taskRunning = false;
    }

    if (!success && httpFailCount >= HTTP_FAIL_LIMIT) {
      LOG(F("[SYSTEM] Too many HTTP failures, restarting ESP"));
      delay(1000);
      apModeActive = true;
      apStartTime = millis();
      AP_Mode();   // start captive portal
    }
  }

  // Firmware check timer
  if (!apModeActive && now - lastFirmwareCheck >= FIRMWARE_CHECK_INTERVAL) {
    if (!taskRunning) {
      taskRunning = true;
      lastFirmwareCheck = now;
      LOG("[OTA] Checking firmware...");
      fetchHTTPResponse(checkFirmwareURL.c_str());
      taskRunning = false;
    } else {
      // GSM task running, defer the firmware check
      firmwareCheckPending = true;
      LOG("[OTA] GSM task running, deferring firmware check");
    }
  }

  if (restartPending && millis() - restartTime > 3000) {
    ESP.restart();
  }
  // AP mode timeout check
  if (apModeActive && millis() - apStartTime > AP_TIMEOUT) {
    LOG("AP timeout reached, turning off Soft AP...");
    // Stop Soft AP and server
    WiFi.softAPdisconnect(true);
    server.end();
    apModeActive = false;
  }
  yield();
}
