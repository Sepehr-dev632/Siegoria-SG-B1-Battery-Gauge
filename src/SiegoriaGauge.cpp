// SiegoriaGauge - driver for the Siegoria SG-B1 Battery Fuel Gauge. Untested on hardware.
// Note: a configuration write is address + data in ONE transfer, and the checksum includes the address.
#include "SiegoriaGauge.h"

// Standard commands (2 bytes, little-endian)
#define CMD_CONTROL   0x00
#define CMD_TEMP      0x06   // 0.1 K
#define CMD_VOLT      0x08   // mV
#define CMD_BSTATUS   0x0A
#define CMD_CURRENT   0x0C   // mA signed
#define CMD_REMCAP    0x10
#define CMD_FCC       0x12
#define CMD_TTE       0x16
#define CMD_SOC       0x2C
#define CMD_SOH       0x2E
#define CMD_OPSTATUS  0x3A
#define CMD_DESIGNCAP 0x3C
#define CMD_MAC       0x3E   // command address
#define CMD_MACDATA   0x40   // 32-byte data buffer
#define CMD_MACSUM    0x60   // checksum, then 0x61 = length

// Configuration parameters. Values are big-endian.
#define DM_TAPER_CURRENT   0x9201  // I2 mA
#define DM_FCC             0x929D  // I2 mAh
#define DM_DESIGN_CAP      0x929F  // I2 mAh
#define DM_DESIGN_ENERGY   0x92A1  // I2 mWh
#define DM_DESIGN_VOLTAGE  0x92A3  // I2 mV
#define DM_EMPTY_VOLTAGE      0x92B4  // I2 mV (0 % point)

bool SiegoriaGauge::write(uint8_t reg, const uint8_t *d, size_t n) {
  _w->beginTransmission(ADDRESS); _w->write(reg); _w->write(d, n);
  bool ok = _w->endTransmission() == 0;
  delay(2);                       // bus-free time between packets
  return ok;
}
bool SiegoriaGauge::read(uint8_t reg, uint8_t *d, size_t n) {
  _w->beginTransmission(ADDRESS); _w->write(reg);
  if (_w->endTransmission(false) != 0) return false;
  if (_w->requestFrom((int)ADDRESS, (int)n) != (int)n) return false;
  for (size_t i = 0; i < n; ++i) d[i] = _w->read();
  delay(2);
  return true;
}
int SiegoriaGauge::readRaw16(uint8_t cmd) {
  uint8_t b[2];
  if (!read(cmd, b, 2)) return -1;
  return (int)(uint16_t)(b[0] | (b[1] << 8));
}
bool SiegoriaGauge::control(uint16_t sub) {
  uint8_t d[2] = {(uint8_t)sub, (uint8_t)(sub >> 8)};
  bool ok = write(CMD_CONTROL, d, 2);
  delay(10);
  return ok;
}
bool SiegoriaGauge::waitOp(uint16_t mask, uint16_t wanted) {
  for (int i = 0; i < 12; ++i) {
    delay(250);
    int st = readRaw16(CMD_OPSTATUS);
    if (st >= 0 && (st & mask) == wanted) return true;
  }
  return false;
}

// Status bits [2:1]: 3 = locked, 2 = unlocked, 1 = full access.
bool SiegoriaGauge::unseal() {
  int op = readRaw16(CMD_OPSTATUS);
  if (op < 0) return fail("i2c");
  if ((op & 6) == 6) {
    delay(4500);  // keep security attempts > 4 s apart
    bool ok = control(0x0414) && control(0x3672) && waitOp(6, 4);   // default unlock key
    if (!ok) { delay(4500); ok = control(0x8000) && control(0x8000) && waitOp(6, 4); }
    if (!ok) return fail("unseal");
  }
  if (!(control(0xFFFF) && control(0xFFFF) && waitOp(6, 2)))       // full access
    return fail("full access");
  return true;
}
bool SiegoriaGauge::enterConfig() {
  const uint8_t enter[2] = {0x90, 0x00};                            // enter configuration mode
  if (!(write(CMD_MAC, enter, 2) && waitOp(0x0400, 0x0400))) return fail("enter cfg");
  return true;
}
bool SiegoriaGauge::exitConfig(bool keep) {
  // 0x0091 = leave configuration mode and apply, 0x0092 = leave without re-init
  return control(keep ? 0x0091 : 0x0092) && waitOp(0x0400, 0);
}
bool SiegoriaGauge::seal() { delay(2000); return control(0x0030) && waitOp(6, 6); }

bool SiegoriaGauge::writeDM(uint16_t addr, const uint8_t *data, uint8_t n) {
  if (n > 32) return fail("dm len");
  uint8_t buf[34];
  buf[0] = (uint8_t)addr; buf[1] = (uint8_t)(addr >> 8);
  memcpy(buf + 2, data, n);
  uint8_t sum = 0;
  for (uint8_t i = 0; i < n + 2; ++i) sum += buf[i];
  const uint8_t trailer[2] = {(uint8_t)(0xFF - sum), (uint8_t)(n + 4)};
  if (!write(CMD_MAC, buf, n + 2) || !write(CMD_MACSUM, trailer, 2)) return fail("dm write");
  delay(100);
  uint8_t back[32];
  if (!readDM(addr, back, n) || memcmp(back, data, n) != 0) return fail("dm verify");
  return true;
}
bool SiegoriaGauge::readDM(uint16_t addr, uint8_t *data, uint8_t n) {
  const uint8_t a[2] = {(uint8_t)addr, (uint8_t)(addr >> 8)};
  if (!write(CMD_MAC, a, 2)) return false;
  delay(20);
  return read(CMD_MACDATA, data, n);
}

static void be16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = (uint8_t)v; }

bool SiegoriaGauge::begin(const SiegoriaGaugeConfig &cfg, TwoWire &wire) {
  _w = &wire;
  if (!present()) return fail("no gauge at 0x55");
  if (readRaw16(0x3C) == cfg.designCapacity_mAh) return true;   // already configured since power-up

  uint16_t energy = cfg.designEnergy_mWh ? cfg.designEnergy_mWh
                                         : (uint16_t)((uint32_t)cfg.designCapacity_mAh * cfg.designVoltage_mV / 1000);
  if (!unseal()) return false;
  bool ok = enterConfig();
  if (ok) {
    uint8_t b[4];
    be16(b, cfg.designCapacity_mAh); be16(b + 2, cfg.designCapacity_mAh);   // full-charge capacity, then design capacity
    ok = writeDM(DM_FCC, b, 4);
    if (ok) { be16(b, energy);                 ok = writeDM(DM_DESIGN_ENERGY, b, 2); }
    if (ok) { be16(b, cfg.designVoltage_mV);   ok = writeDM(DM_DESIGN_VOLTAGE, b, 2); }
    if (ok) { be16(b, cfg.terminateVoltage_mV);ok = writeDM(DM_EMPTY_VOLTAGE, b, 2); }
    if (ok) { be16(b, cfg.taperCurrent_mA);    ok = writeDM(DM_TAPER_CURRENT, b, 2); }
    bool exited = exitConfig(ok);
    ok = ok && exited;
  }
  seal();
  return ok && readRaw16(CMD_DESIGNCAP) == cfg.designCapacity_mAh ? true : fail(_err[0] ? _err : "verify");
}

bool SiegoriaGauge::present() {
  _w->beginTransmission(ADDRESS);
  return _w->endTransmission() == 0;
}
int SiegoriaGauge::soc()               { int v = readRaw16(CMD_SOC); return (v < 0 || v > 100) ? -1 : v; }
int SiegoriaGauge::voltage()           { return readRaw16(CMD_VOLT); }
int SiegoriaGauge::current()           { int v = readRaw16(CMD_CURRENT); return v < 0 ? INT16_MIN : (int16_t)(uint16_t)v; }
float SiegoriaGauge::temp()            { int v = readRaw16(CMD_TEMP); return v < 0 ? NAN : v / 10.0f - 273.15f; }
int SiegoriaGauge::remainingCapacity() { return readRaw16(CMD_REMCAP); }
int SiegoriaGauge::fullChargeCapacity(){ return readRaw16(CMD_FCC); }
int SiegoriaGauge::timeToEmpty()       { int v = readRaw16(CMD_TTE); return v == 0xFFFF ? -1 : v; }
int SiegoriaGauge::stateOfHealth()     { int v = readRaw16(CMD_SOH); return v < 0 ? -1 : min(v, 100); }
uint16_t SiegoriaGauge::batteryStatus(){ int v = readRaw16(CMD_BSTATUS); return v < 0 ? 0xFFFF : (uint16_t)v; }
bool SiegoriaGauge::isCharging()       { uint16_t s = batteryStatus(); return s != 0xFFFF && !(s & 0x0001); }
