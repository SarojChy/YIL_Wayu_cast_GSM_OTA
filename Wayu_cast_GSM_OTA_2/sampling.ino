SensorData sampleSensors(uint8_t samples, uint32_t interval_ms) {
  SensorData out;

  float sum_p25 = 0, sum_p10 = 0;
  float sum_h = 0, sum_t = 0;
  float sum_temp_bmp = 0, sum_press_bmp = 0;

  uint8_t cnt_pm = 0, cnt_dht = 0, cnt_bmp = 0;

  for (uint8_t i = 0; i < samples; i++) {

    uint32_t startTime = millis();

    //    error = my_sds.read(&p25, &p10);
    bool pm_ok = readSDS(p25, p10);


    float h = dht.readHumidity();
    float t = dht.readTemperature();

    float tb = NAN;
    float pb = NAN;

    if (bmpOK) {
      tb = bmp.readTemperature();
      pb = bmp.readPressure();
    } else {
      LOG("BMP not found");
    }

    // ----- DHT -----
    if (!isnan(h) && !isnan(t)) {
      sum_h += h;
      sum_t += t;
      cnt_dht++;
    }

    // ----- PM -----
    if (pm_ok && p10 >= 0 && p25 >= 0) {
      sum_p10 += p10;
      sum_p25 += p25;
      cnt_pm++;
    }

    // ----- BMP -----
    if (!isnan(tb) && pb > 0) {
      sum_temp_bmp += tb;
      sum_press_bmp += pb;
      cnt_bmp++;
    }

    // ---- Wait for interval ----
    while (millis() - startTime < interval_ms) {
      yield();      // feed watchdog
      delay(1);     // small safe delay
    }
    LOG("Sampling: " + String(i));
    LOGF("SDS011: PM2.5 = %.2f ug/m3, PM10 = %.2f ug/m3", p25, p10);
    LOGF("DHT11 : Temp = %.1f C, Hum = %.1f %%", t, h);
    LOGF("BMP280: Temp = %.1f C, Pres = %.2f hPa", tb, pb);
  }

  out.valid_dht = cnt_dht > 0;
  out.valid_pm  = cnt_pm  > 0;
  out.valid_bmp = cnt_bmp > 0;

  out.h  = out.valid_dht ? sum_h / cnt_dht : -1.0;
  out.t  = out.valid_dht ? sum_t / cnt_dht : -273.0;   // use impossible value for temp
  out.p10 = out.valid_pm ? sum_p10 / cnt_pm : -1.0;
  out.p25 = out.valid_pm ? sum_p25 / cnt_pm : -1.0;
  out.temp_bmp180   = out.valid_bmp ? sum_temp_bmp / cnt_bmp : -273.0;
  out.pressr_bmp180 = out.valid_bmp ? sum_press_bmp / cnt_bmp : -1.0;

  return out;
}
