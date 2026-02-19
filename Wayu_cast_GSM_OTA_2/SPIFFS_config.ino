
// Initialize SPIFFS
void initSPIFFS() {
  if (!SPIFFS.begin()) {
    LOG(F("An error has occurred while mounting SPIFFS"));
  }
  LOG(F("SPIFFS mounted successfully"));
}
// Write file to SPIFFS
void writeFile(fs::FS &fs, const char * path, const char * message) {
  LOGF("Writing file: %s\r\n", path);

  File file = fs.open(path, "w");
  if (!file) {
    LOG(F("- failed to open file for writing"));
    return;
  }
  if (file.print(message)) {
    LOG(F("- file written"));
  } else {
    LOG(F("- frite failed"));
  }
}

// Read File from SPIFFS
String readFile(fs::FS &fs, const char * path) {
  if (!fs.exists(path)) {
    LOGF("File %s does not exist\n", path);
    return "";
  }

  File file = fs.open(path, "r");
  if (!file) {
    LOG(F("- failed to open file"));
    return "";
  }

  return file.readStringUntil('\n');
}
String readRawVersion() {
  String pv = readFile(SPIFFS, VERSION_PATH);
  if (pv == "") {
    return "0.0.0"; // Default if file is missing
  }
  LOG("Previous Version: " + String(pv));
  return pv;
}
