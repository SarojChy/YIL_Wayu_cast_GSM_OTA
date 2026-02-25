String readHTTPBody(int totalLen) {
  const uint16_t CHUNK_SIZE = 512;
  uint32_t offset = 0;
  String fullResponse = "";

  while (offset < totalLen) {
    uint16_t chunk = min((uint32_t)CHUNK_SIZE, totalLen - offset);

    String cmd = "AT+HTTPREAD=" + String(offset) + "," + String(chunk);
    LOG(">" + cmd);
    modem.println(cmd);

    // Wait for +HTTPREAD: <len>
    String line;
    unsigned long timeout = millis() + 10000;
    while (millis() < timeout) {
      if (modem.available()) {
        line = modem.readStringUntil('\n');
        line.trim();
        if (line.startsWith("+HTTPREAD:")) {
          break;
        }
      }
      yield();
      delay(1);
    }
    if (!line.startsWith("+HTTPREAD:")) {
      LOG("[ERROR] No +HTTPREAD header");
      return fullResponse;
    }

    // Read actual body chunk
    String bodyChunk = "";
    unsigned long dataStart = millis();

    while (millis() - dataStart < 5000)
    {
      while (modem.available())
      {
        char c = modem.read();
        bodyChunk += c;
        if (bodyChunk.length() >= chunk)
          break;
      }

      if (bodyChunk.length() >= chunk)
        break;
      yield();
      delay(2);
    }

    LOG("[BODY]");
    LOG(bodyChunk);
    fullResponse += bodyChunk;
    offset += chunk;
    yield();
    delay(30);
  }
  return fullResponse;
}

bool fetchHTTPResponse(const char* url) {
  LOG("\n===== START HTTP GET =====");
  int status, totalLen;
  httpSetURL(url);
  while (modem.available()) modem.read();
  modem.println("AT+HTTPACTION=0");
  if (!waitHTTPAction(status, totalLen, 60000)) {
    LOG("[HTTP] HTTPACTION failed");
    return false;
  }

  if (status != 200) {
    LOGF("[HTTP] Bad status: %d\n", status);
    return false;
  }

  LOGF("[HTTP] Total bytes: %d\n", totalLen);

  if (totalLen > 0) {
    LOG("[HTTP] GET complete");
    String response = readHTTPBody(totalLen);
    //    LOG("\n===== SERVER RESPONSE =====");
    //    LOG(response);
    //    LOG("===========================");
    if (parseJson(response, OTA_GSM)) {
      return true;
    }
    else {
      return false;
    }
  }
  return false;
}



bool httpPost(const char* url,
              const char* body,
              const char* contentType,
              String& response,
              bool useSSL) {
  int status = 0;
  int dataLen = 0;
  response = "";

  // Set URL
  httpSetURL(url);

  //Set Content-Type
  String ctCmd = "AT+HTTPPARA=\"CONTENT\",\"" + String(contentType) + "\"";
  if (sendAT(ctCmd.c_str()).indexOf("OK") == -1) {
    LOG("[HTTP] Failed to set CONTENT type");
    return false;
  }

  // Upload POST body
  int bodyLength = strlen(body);
  String dataCmd = "AT+HTTPDATA=" + String(bodyLength) + ",10000";

  String resp = sendAT(dataCmd.c_str(), 2000);
  if (resp.indexOf("DOWNLOAD") == -1) {
    LOG("[HTTP] HTTPDATA failed - no DOWNLOAD prompt");
    return false;
  }

  LOG("[HTTP] Sending body...");
  modem.print(body);
  modem.flush();
  delay(300);

  // Execute POST
  while (modem.available()) modem.read();
  LOG(">> AT+HTTPACTION=1");
  modem.println("AT+HTTPACTION=1");

  if (!waitHTTPAction(status, dataLen, 30000)) {
    LOG("[HTTP] HTTPACTION timeout");
    return false;
  }
  LOGF("[HTTP] Status = %d, Response length = %d\n", status, dataLen);
  if (status != 200 && status != 201) {

    LOGF("[HTTP] Bad status: %d → aborting\n", status);
    return false;
  }
  // Read response body
  if (dataLen > 0) {
    response = readHTTPBody(dataLen);
    //    LOG("\n===== SERVER RESPONSE BODY =====");
    //    LOG(response);
    //    LOG("================================");
  } else {
    LOG("[HTTP] No response body");
  }

  LOG("[HTTP] POST finished successfully");
  return true;
}
