int readHTTPChunk(uint32_t offset, uint16_t chunkSize, uint8_t *buf)
{
  modem.printf("AT+HTTPREAD=%lu,%u\r\n", offset, chunkSize);

  //Wait for header
  uint32_t start = millis();
  char line[64];
  int lineIndex = 0;
  bool headerFound = false;

  while (millis() - start < 1000) {
    while (modem.available()) {
      char c = modem.read();
      if (c == '\r') continue; // ignore \r
      if (c == '\n') {
        line[lineIndex] = 0;
        lineIndex = 0;

        if (strncmp(line, "+HTTPREAD:", 10) == 0) {
          headerFound = true;
          goto HEADER_DONE;
        }
        continue;
      }
      if (lineIndex < sizeof(line) - 1) line[lineIndex++] = c;
    }
    yield();
  }

  LOG("[HTTP] Timeout waiting for +HTTPREAD header");
  return -1;

HEADER_DONE:

  // Parse advertised length
  int advertisedLen = atoi(line + 10);
  if (advertisedLen <= 0) {
    LOG("[HTTP] Advertised 0 bytes");
    return 0;
  }

  //Read exact binary
  int received = 0;
  start = millis();
  while (received < advertisedLen && millis() - start < 100) {
    if (modem.available()) {
      buf[received++] = modem.read();
      start = millis();
    }
    yield();
  }

  if (received != advertisedLen) {
    LOGF("[HTTP] Short read %d/%d\n", received, advertisedLen);
    return -1;
  }

  //Flush trailing OK
  delay(10);
  //  while (modem.available()) modem.read();

  // Wait for "OK"
  start = millis();
  lineIndex = 0;

  while (millis() - start < 100) {
    while (modem.available()) {
      char c = modem.read();
      if (c == '\r') continue;
      if (c == '\n') {
        line[lineIndex] = 0;
        if (strcmp(line, "OK") == 0) {
          return received;
        }
        lineIndex = 0;
        continue;
      }
      if (lineIndex < sizeof(line) - 1) line[lineIndex++] = c;
    }
  }


  LOGF("%d\n", received);

  return received;
}


bool performOTA(const char* url) {
  LOG("\n===== START OTA =====");

  int status, totalLen;

  //Set URL and perform HTTP GET
  httpSetURL(url);
  while (modem.available()) modem.read(); // clear buffer
  modem.println("AT+HTTPACTION=0");       // GET

  if (!waitHTTPAction(status, totalLen, 60000)) {
    LOG("[OTA] HTTPACTION failed");
    return false;
  }

  if (status != 200) {
    LOGF("[OTA] HTTP Status: %d, aborting\n", status);
    return false;
  }

  LOGF("[OTA] Firmware Size: %d bytes\n", totalLen);

  //Start OTA update
  if (!Update.begin(totalLen)) {
    LOG("[OTA] Not enough space for OTA");
    return false;
  }

  LOG("[OTA] Updating firmware...");

  //Read firmware in chunks and write to OTA
  const uint16_t CHUNK_SIZE = 1024;
  uint32_t offset = 0;
  uint8_t buf[CHUNK_SIZE];

  while (offset < totalLen) {
    uint16_t chunk = min((uint32_t)CHUNK_SIZE, totalLen - offset);
    int received = 0;
    bool success = false;

    //Retry loop per chunk
    for (uint8_t retry = 0; retry < 3; retry++) {
      received = readHTTPChunk(offset, chunk, buf);

      if (received == chunk) {
        success = true;  // chunk read successfully
        break;           // exit retry loop
      }
      LOGF("[OTA] Retry chunk at offset %u, attempt %u\n", offset, retry + 1);

      while (modem.available()) modem.read();  // flush garbage
      delay(300);
    }
    if (!success) {
      LOGF("[OTA] Failed to read chunk at offset %u\n", offset);
      //      Update.abort();
      return false;
    }

    //    // Print first 8 bytes
    //    LOG("  Head: ");
    //    for (int i = 0; i < 8 && i < received; i++) {
    //      LOGF("%02X ", buf[i]);
    //    }
    //
    //    // Print last 8 bytes
    //    LOG(" | Tail: ");
    //    for (int i = max(0, received - 8); i < received; i++) {
    //      LOGF("%02X ", buf[i]);
    //    }

    // Write to flash
    size_t written = Update.write(buf, received);
    if (written != received) {
      LOG("[OTA] Flash write failed");
      //      Update.abort();
      return false;
    }
    offset += written;
    LOGF("[OTA] Progress %u/%u\n", offset, totalLen);

    yield();
    delay(20);
  }

  // 4. Finish OTA
  if (Update.end(true)) {
    if (Update.isFinished()) {
      if (!Update.hasError()) {
        LOG("[OTA] SUCCESS! Rebooting...");
        delay(1000);
        return true;
      }
      else {
        LOGF("[OTA] Update has error: %s\n", Update.getErrorString());
        return false;
      }
    } else {
      LOG("[OTA] Update not finished properly");
      return false;
    }
  } else {
    LOGF("[OTA] Update failed: %s\n", Update.getErrorString());
    return false;
  }
}

//bool performOTA(const char* url) {
//  LOG("\n===== START OTA =====");
//
//  int status, totalLen;
//
//  // 1. Set URL and perform HTTP GET
//  httpSetURL(url);
//  while (modem.available()) modem.read(); // clear buffer
//  modem.println("AT+HTTPACTION=0");       // GET
//
//  if (!waitHTTPAction(status, totalLen, 60000)) {
//    LOG("[OTA] HTTPACTION failed");
//    return false;
//  }
//
//  if (status != 200) {
//    LOGF("[OTA] HTTP Status: %d, aborting\n", status);
//    return false;
//  }
//
//  LOGF("[OTA] Firmware Size: %d bytes\n", totalLen);
//
//  // 2. Start OTA update
//  if (!Update.begin(totalLen)) {
//    LOG("[OTA] Not enough space for OTA");
//    return false;
//  }
//
//  LOG("[OTA] Updating firmware...");
//
//  // 3. Read firmware in chunks and write to OTA
//  const uint16_t CHUNK_SIZE = 1024; // read max 256 bytes per AT command
//  uint32_t offset = 0;
//
//  while (offset < totalLen) {
//    uint16_t chunk = min((uint32_t)CHUNK_SIZE, totalLen - offset);
//
//    String cmdd = "AT+HTTPREAD=" + String(offset) + "," + String(chunk);
//    String response = sendAT(cmdd.c_str(), 10);
//    //    LOG("...");
//    //    LOG(response);
//    //    LOG("...");
//    // ──────────────────────────────────────────────
//    //  Better parsing – look for the real data block
//    // ──────────────────────────────────────────────
//    int pos = response.indexOf("+HTTPREAD: ");
//    if (pos == -1) {
//      LOG("[OTA] No +HTTPREAD: header → modem error?");
//      return false;
//    }
//
//    pos += 11;  // skip "+HTTPREAD: "
//
//    // Read the length field
//    String lenStr;
//    while (pos < response.length() && isDigit(response[pos])) {
//      lenStr += response[pos++];
//    }
//
//    uint16_t advertised_len = lenStr.toInt();
//    if (advertised_len == 0) {
//      LOG("[OTA] +HTTPREAD: 0 → no more data or error");
//      // you may want to retry once or abort
//      return false;
//    }
//
//    if (advertised_len > chunk) {
//      LOGF("[OTA] Modem returned more than requested! %d > %d\n", advertised_len, chunk);
//      // safety – but should not happen
//    }
//
//    // Now skip until the actual binary data starts
//    // Usually right after the number + \r\n
//    while (pos < response.length() && response[pos] != '\n') pos++;
//    if (pos < response.length()) pos++;  // skip \n
//
//    // The next 'advertised_len' bytes are the payload
//    uint16_t available_in_string = response.length() - pos;
//    uint16_t to_copy = min(advertised_len, available_in_string);
//
//    if (to_copy == 0) {
//      LOG("[OTA] No payload data after header");
//      return false;
//    }
//
//    // Copy only the real payload bytes
//    uint8_t buf[CHUNK_SIZE];
//    memcpy(buf, response.c_str() + pos, to_copy);
//
//    // Write what we actually got
//    size_t written = Update.write(buf, to_copy);
//
//    if (written != to_copy) {
//      LOGF("[OTA] Write failed – wrote %d of %d\n", written, to_copy);
//      return false;
//    }
//
//    offset += written;
//    LOGF("[OTA] Progress: %u / %d  (chunk wrote %d)\n", offset, totalLen, written);
//
//    // Optional: check if we got less than requested → could retry that chunk
//    if (to_copy < advertised_len || to_copy < chunk) {
//      LOG("[OTA] Short read – consider retry logic here");
//      // For now we continue – but this is risky for firmware
//      // Better → abort or retry the same offset
//      return false;
//    }
//
//    yield();
//    delay(20);
//  }
//  // 4. Finish OTA
//  if (Update.end(true)) {
//    if (Update.isFinished()) {
//      if (!Update.hasError()) {
//        LOG("[OTA] SUCCESS! Rebooting...");
//        delay(1000);
//        return true;
//      }
//      else {
//        LOGF("[OTA] Update has error: %s\n", Update.getErrorString());
//        return false;
//      }
//    } else {
//      LOG("[OTA] Update not finished properly");
//      return false;
//    }
//  } else {
//    LOGF("[OTA] Update failed: %s\n", Update.getErrorString());
//    return false;
//  }
//}
