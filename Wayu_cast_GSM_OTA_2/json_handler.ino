
size_t buildJson(
  char *buffer,
  size_t bufferSize,
  const char *device_id,
  float p25,
  float p10,
  float h,
  float t,
  float temp_bmp180,
  float pressr_bmp180
) {
  StaticJsonDocument<256> doc;

  // Top-level UID
  doc["uid"] = device_id;

  // Nested object: mes
  JsonObject mes = doc.createNestedObject("mes");
  // DHT Humidity
  if (h >= 0) mes["dhu"] = round(h * 100) / 100.0;
  else         mes["dhu"] = "N/A";

  // DHT Temperature
  if (t >= 0) mes["dte"] = round(t * 100) / 100.0;
  else         mes["dte"] = "N/A";

  // BMP Pressure (raw)
  if (pressr_bmp180 >= 0) mes["bpr"] = round(pressr_bmp180 * 100) / 100.0;
  else                    mes["bpr"] = "N/A";

  // BMP Pressure with height
  if (pressr_bmp180 >= 0) mes["bpre"] = round(pressr_bmp180 * 100) / 100.0;
  else                    mes["bpre"] = "N/A";

  // BMP Temperature
  if (temp_bmp180 >= 0) mes["bte"] = round(temp_bmp180 * 100) / 100.0;
  else                  mes["bte"] = "N/A";

  // PM10
  if (p10 >= 0) mes["sp1"] = round(p10 * 100) / 100.0;
  else           mes["sp1"] = "N/A";

  // PM2.5
  if (p25 >= 0) mes["sp2"] = round(p25 * 100) / 100.0;
  else           mes["sp2"] = "N/A";


  // Serialize JSON into the provided buffer
  return serializeJson(doc, buffer, bufferSize);
}
