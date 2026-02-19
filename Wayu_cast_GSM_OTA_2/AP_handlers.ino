

void AP_Mode() {
  LOG(F("Starting AP Mode..."));

  WiFi.disconnect(true);
  WiFi.softAP("Wayu-Cast", "wayu12345");

  LOG(F("AP IP: "));
  Serial.println(WiFi.softAPIP());

  // Start DNS server (redirect all domains to ESP IP)
  dnsServer.start(DNS_PORT, "*", WiFi.softAPIP());

  // Serve your existing HTML page for root GET
  server.on("/", HTTP_GET, [](AsyncWebServerRequest * request) {
    request->send(SPIFFS, "/AP.html", "text/html");
  });

  // Handle form submission
  server.on("/", HTTP_POST, [](AsyncWebServerRequest * request) {
    if (request->hasParam(PARAM_INPUT_1, true)) {
      deviceID = request->getParam(PARAM_INPUT_1, true)->value();
      writeFile(SPIFFS, deviceIDPath, deviceID.c_str());
      LOG(F("Device ID saved: "));
      LOG(deviceID);
    }

    // Show confirmation text
    request->send(200, "text/html", R"rawliteral(
      <h2 style='text-align:center;margin-top:50px;'>Saved. Restarting...</h2>
      <p style='text-align:center;'>Please wait while the device reboots.</p>
    )rawliteral");

    // Schedule safe restart
    restartPending = true;
    restartTime = millis();
  });

  // Catch-all route for captive portal
  server.onNotFound([](AsyncWebServerRequest * request) {
    // Redirect all unknown requests to root page
    request->redirect("/");
  });

  server.begin();
  LOG(F("Web server started"));
  yield();
}
