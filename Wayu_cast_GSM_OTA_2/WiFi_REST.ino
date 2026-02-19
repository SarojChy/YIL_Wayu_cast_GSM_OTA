bool connectWiFi(uint32_t timeoutMs) {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  LOG("Connecting to WiFi");

  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start >= timeoutMs) {
      LOG("\nWiFi connection timeout");
      return false;
    }
    yield();
    delay(500);
    LOG(".");
  }

  LOG("\nWiFi connected");
  LOG("IP: ");
  Serial.println(WiFi.localIP());
  return true;
}

void stopWiFi()
{
  // Close any open connections
  WiFi.disconnect(true);   // true = erase AP config
  delay(100);
  WiFi.mode(WIFI_OFF);     // turn off WiFi hardware
  delay(100);
  WiFi.forceSleepBegin();  // put WiFi into sleep
  delay(100);
  Serial.println("WiFi stopped");

}


bool sendDataToServer() {
  bool responseStatus = false;
  if (WiFi.status() == WL_CONNECTED) {

    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient https;
    https.begin(client, WiFi_SSL_URL);
    https.addHeader("Content-Type", "application/json");
    int httpResponseCode = -1;
    String response = "";
    for (int attempt = 1; attempt <= 3; attempt++) {
      httpResponseCode = https.GET();
      LOG("Attempt " + String(attempt) + " - Http POST response: " + String(httpResponseCode));
      response = https.getString();
      if (httpResponseCode == 200) {
        LOG("Success");
        parseJson(response, OTA_WIFI);
        responseStatus = true;
        break;
      } else {
        responseStatus = false;
        LOG(response);
        LOG("Error sending data. Response code: " + String(httpResponseCode));
      }
      yield();
      delay(500);
    }
    //    Serial.println(response);
    https.end();

  }
  else {
    responseStatus = false;
    LOG("WiFi Not Connected While HTTP");
  }
  return responseStatus;
}

bool performOTA_Stream(String path) {
  if (WiFi.status() != WL_CONNECTED) {
    LOG("WiFi not connected");
    return false;
  }
  String Url = WiFi_SSLdomain + path;
  LOG(Url);

  std::unique_ptr<BearSSL::WiFiClientSecure> client(
    new BearSSL::WiFiClientSecure);

  client->setInsecure();
  client->setBufferSizes(512, 512);   // important
  client->setTimeout(60000);

  HTTPClient https;
  https.setTimeout(60000);

  LOG("Connecting to firmware server...");
  if (!https.begin(*client, Url)) {
    LOG("HTTPS begin failed");
    return false;
  }

  int httpCode = https.GET();
  LOG("HTTP code: " + String(httpCode));


  if (httpCode != 200) {
    LOG("Firmware download failed");
    https.end();
    return false;
  }
  int contentLength = https.getSize();
  LOG("Firmware size: " + String(contentLength));

  if (contentLength <= 0) {
    LOG("Invalid firmware size");
    https.end();
    return false;
  }
  LOG("Firmware size: " + String(contentLength));

  Update.onProgress([](size_t progress, size_t total) {
    if (total == 0) return;

    static int last_percent = -1;
    int percent = (progress * 100) / total;

    if (percent != last_percent) {
      LOG("OTA Progress: " + String(percent) + "%");
      //      Serial.printf("Free heap before OTA: %u\n", ESP.getFreeHeap());

      last_percent = percent;
    }
  });

  if (contentLength <= 0) {
    LOG("Invalid firmware size");
    https.end();
    return false;
  }

  if (!Update.begin(contentLength)) {
    Serial.println("Not enough space for OTA");
    Update.printError(Serial);
    https.end();
    return false;
  }

  Serial.println("Starting firmware write...");

  WiFiClient *stream = https.getStreamPtr();
  size_t written = Update.writeStream(*stream);

  Serial.println("Written bytes: " + String(written));

  if (written != (size_t)contentLength) {
    Serial.println("Written size mismatch");
    //    Update.abort();
    https.end();
    return false;
  }

  if (!Update.end()) {
    Serial.println("Update.end() failed");
    Update.printError(Serial);
    https.end();
    return false;
  }
  if (!Update.isFinished()) {
    Serial.println("Update not finished");
    https.end();
    return false;
  }
  Serial.println("OTA successful! Rebooting...");
  https.end();
  return true;
}
