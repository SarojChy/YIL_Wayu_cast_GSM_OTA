bool doTask() {
  bool detected = isBMPConnected(0x77);
  if (detected && !bmpOK) {
    LOG("BMP detected, initializing...");
    if (bmp.begin()) {
      bmpOK = true;
      LOG("BMP initialized successfully");
    } else {
      bmpOK = false;
      LOG("BMP init failed");
    }
  }

  if (!detected && bmpOK) {
    bmpOK = false;
    LOG("BMP disconnected!");
  }
  LOG("===== SDS Wakeup =====");
  sdsSerial.write(wakeCmd, 19);
  delay(100);
  while (sdsSerial.available()) sdsSerial.read();
  uint32_t warmupStart = millis();
  while (millis() - warmupStart < 45000) {
    yield();
    delay(10);
  }
  LOG("===== Sampling Started =====");
  LOG(".......................");
  SensorData s = sampleSensors(8, 4000);
  char jsonPayload[256];
  buildJson(
    jsonPayload,
    sizeof(jsonPayload),
    deviceID.c_str(),
    s.p25,
    s.p10,
    s.h,
    s.t,
    s.temp_bmp180,
    s.pressr_bmp180
  );

  LOG("===== Sampling Done =====");
  sdsSerial.write(sleepCmd, 19);
  delay(100);


  LOG(jsonPayload);
  LOG(".......................");
  String serverResponse;
  bool ok = httpPost(
              HTTP_URL_POST.c_str(),
              jsonPayload,
              "application/json",
              serverResponse
            );

  if (ok)
  {
    //    Serial.println("\nPOST SUCCESS");
    return true;
  }
  else
  {
    //    Serial.println("\nPOST FAILED");
    return false;
  }

}
