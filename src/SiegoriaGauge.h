// SiegoriaGauge - driver for the Siegoria SG-B1 Battery Fuel Gauge (1-cell Li-ion / Li-polymer).
// License: MIT.
//
// The gauge keeps its configuration in volatile memory only. After every power loss of the gauge
// (cell disconnected, or the protector cut off) it falls back to factory defaults (3000 mAh).
// Wiring: BAT (B) = cell side, PACK (P) = charger side. Host GND goes to PACK- (P-), never to BAT- (B-).
// Current scaling is not final yet: current and capacity may read about half of the real value (see README).
// This library writes YOUR cell's data in begin(), at every boot. It never programs one-time memory.
#pragma once
#include <Arduino.h>
#include <Wire.h>

struct SiegoriaGaugeConfig {
  uint16_t designCapacity_mAh;          // REQUIRED: cell nominal capacity, e.g. 2500 for an 18650
  uint16_t designEnergy_mWh   = 0;      // 0 = capacity x 3.7 V
  uint16_t terminateVoltage_mV = 3000;  // 0 % point. Keep >= 2800 for cell life
  uint16_t taperCurrent_mA    = 100;    // charge-termination current of YOUR charger (typically ~1/10 of the charge current)
  uint16_t designVoltage_mV   = 3700;   // nominal cell voltage (3.7 V Li-ion / LiPo, 3.85 V LiHV)
};

class SiegoriaGauge {
 public:
  static const uint8_t ADDRESS = 0x55;   // fixed 7-bit I2C address

  // Probe the gauge and write the config (only if it differs).
  // Returns false if the gauge does not answer or the config write fails.
  bool begin(const SiegoriaGaugeConfig &cfg, TwoWire &wire = Wire);

  bool    present();          // gauge answers on I2C
  int     soc();              // state of charge, % (0..100), -1 on error
  int     voltage();          // cell voltage, mV, -1 on error
  int     current();          // mA, + = charging, - = discharging; INT16_MIN on error
  float   temp();             // deg C (sensor inside the gauge), NAN on error
  int     remainingCapacity();// mAh
  int     fullChargeCapacity();// mAh (learned)
  int     timeToEmpty();      // minutes, -1 = not discharging / error
  int     stateOfHealth();    // %
  uint16_t batteryStatus();   // raw BatteryStatus() register, 0xFFFF on error
  bool    isCharging();       // from BatteryStatus DSG bit

  // Write/read a configuration parameter (big-endian bytes).
  // Advanced use only; begin() already writes everything you need.
  bool    writeDM(uint16_t addr, const uint8_t *data, uint8_t n);
  bool    readDM(uint16_t addr, uint8_t *data, uint8_t n);
  int     readRaw16(uint8_t cmd); // any standard command, little-endian, -1 on error

  const char *lastError() { return _err; }

 private:
  TwoWire *_w = nullptr;
  const char *_err = "";
  bool write(uint8_t reg, const uint8_t *d, size_t n);
  bool read(uint8_t reg, uint8_t *d, size_t n);
  bool control(uint16_t sub);
  bool waitOp(uint16_t mask, uint16_t wanted);
  bool unseal();
  bool enterConfig();
  bool exitConfig(bool keep);
  bool seal();
  bool fail(const char *e) { _err = e; return false; }
};
