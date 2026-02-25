
//bool saveVersionToSPIFFS(Version v) {
//  File f = SPIFFS.open(VERSION_FILE, "w");
//  if (!f) {
//    LOG("Failed to open version file for writing");
//    return false;
//  }
//
//  f.printf("%d.%d.%d", v.major, v.minor, v.patch);
//  f.close();
//  return true;
//}
//bool loadVersionFromSPIFFS(Version &v) {
//  if (!SPIFFS.exists(VERSION_FILE)) {
//    LOG("Version file not found, using 0.0.0");
//    v = {0, 0, 0};
//    return false;
//  }
//
//  File f = SPIFFS.open(VERSION_FILE, "r");
//  if (!f) {
//    v = {0, 0, 0};
//    return false;
//  }
//
//  String s = f.readStringUntil('\n');
//  s.trim();
//  f.close();
//
//  sscanf(s.c_str(), "%hhu.%hhu.%hhu",
//         &v.major, &v.minor, &v.patch);
//
//  LOGF("Loaded version from SPIFFS: %d.%d.%d\n",
//                v.major, v.minor, v.patch);
//
//  return true;
//}


//int compareVersion(const Version& a, const Version& b)
//{
//  if (a.major != b.major)
//    return (a.major > b.major) ? 1 : -1;
//
//  if (a.minor != b.minor)
//    return (a.minor > b.minor) ? 1 : -1;
//
//  if (a.patch != b.patch)
//    return (a.patch > b.patch) ? 1 : -1;
//
//  return 0; // equal
//}


bool parseJson(const String& json, OtaMode Mode)
{
  StaticJsonDocument<256> doc;

  DeserializationError err = deserializeJson(doc, json);
  if (err) {
    LOG("JSON parse failed: ");
    LOG(err.c_str());
    return false;
  }

  if (!doc.containsKey("version") || !doc.containsKey("bin")) {
    LOG("Firmware already up to date." + readRawVersion());

    return false;
  }

  const char* versionStr = doc["version"];
  const char* binPath    = doc["bin"];
  uint32_t fileSize      = doc["size"];

  //  Version newV;
  //  if (sscanf(versionStr, "%hhu.%hhu.%hhu",
  //             &newV.major, &newV.minor, &newV.patch) != 3)
  //  {
  //    LOG("Invalid version format");
  //    return false;
  //  }
  //
  //  Version oldV;
  //  loadVersionFromSPIFFS(oldV);
  //
  //  LOG("---- Version Check ----");
  //  LOGF("Saved : %d.%d.%d\n", oldV.major, oldV.minor, oldV.patch);
  //  LOGF("Server: %d.%d.%d\n", newV.major, newV.minor, newV.patch);
  LOG("Version: ");
  LOG(versionStr);
  LOG("Bin Path: ");
  LOG(binPath);
  LOGF("Size    : % ld", fileSize);

  //  int cmp = compareVersion(newV, oldV);
  //
  //  if (cmp == 0) {
  //    LOG("Firmware already up to date.");
  //    return false;
  //  }
  //
  //  if (cmp < 0) {
  //    LOG("Server firmware is older. Skipping.");
  //    return false;
  //  }

  LOG("Newer firmware detected. Starting OTA...");
  bool otaSuccess = false;

  switch (Mode) {
    case OTA_GSM:
      {
        String firmwareUrl = MainDomain + binPath;
        otaSuccess = performOTA(firmwareUrl.c_str());
      }
      break;
    case OTA_WIFI:
      otaSuccess = performOTA_Stream(binPath);
      break;
  }
  if (!otaSuccess) {
    LOG("OTA failed!");
    return false;
  }

  LOG("Saving new firmware version...");
  writeFile(SPIFFS, VERSION_PATH, versionStr);
  //  saveVersionToSPIFFS(newV);

  LOG("Rebooting...");
  delay(1000);
  ESP.restart();
  return true;
}
