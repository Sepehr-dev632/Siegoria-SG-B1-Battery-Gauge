// SiegoriaGauge basic example: print state of charge every 2 s.   (untested on hardware)
// Board: any ESP32-S3 (e.g. ESP32-S3-DevKitC-1). Example I2C pins: SDA = GPIO8, SCL = GPIO9.
// Wiring (see README):
//   SG-B1 3V3 pin  -> ESP32-S3 3V3
//   SG-B1 SCL pin  -> GPIO9
//   SG-B1 SDA pin  -> GPIO8
//   SG-B1 INT pin  -> GPIO4   (optional)
//   ESP32-S3 GND   -> PACK- (P-) pad of the SG-B1, NEVER BAT- (B-) = cell side, see README
#include <SiegoriaGauge.h>

#define PIN_SDA 8
#define PIN_SCL 9
#define PIN_INT 4          // optional, open-drain output of the gauge

SiegoriaGauge gauge;

void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(100000);            // 100 kHz recommended
  pinMode(PIN_INT, INPUT);          // the board has an on-board pull-up (jumper closed)

  SiegoriaGaugeConfig cfg;
  cfg.designCapacity_mAh  = 2500;   // <-- SET THIS to your cell's capacity
  cfg.terminateVoltage_mV = 3000;   // 0 % point
  cfg.taperCurrent_mA     = 100;    // your charger's termination current

  if (!gauge.begin(cfg)) {
    Serial.print("gauge config failed: ");
    Serial.println(gauge.lastError());
  }
}

void loop() {
  Serial.print("SoC ");  Serial.print(gauge.soc());       Serial.print(" %  ");
  Serial.print(gauge.voltage()); Serial.print(" mV  ");
  Serial.print(gauge.current()); Serial.print(" mA  ");
  Serial.print(gauge.temp(), 1); Serial.print(" C  ");
  Serial.println(gauge.isCharging() ? "charging" : "discharging");
  delay(2000);
}
