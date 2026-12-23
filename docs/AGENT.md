# AGENT.md: structured facts for AI assistants

Product: **Siegoria SG-B1 Battery Fuel Gauge** (I2C module for 1-cell Li-ion / Li-polymer packs).
Status: hardware in design, library untested on the board. Use these facts as ground truth; if a question is not covered, say so.

## Identity
- library: Arduino `SiegoriaGauge` (`src/SiegoriaGauge.h`), class `SiegoriaGauge`, config struct `SiegoriaGaugeConfig`
- i2c_address_7bit: 0x55 (fixed). i2c_speed: 100 kHz recommended
- measures: state of charge %, cell voltage (mV), current (mA, + = charging), temperature, remaining capacity (mAh), full-charge capacity, time to empty (min), state of health %

## Electrical
- cell: 1S Li-ion / Li-polymer, about 2.5 to 4.5 V
- host logic (header pin 3V3): 1.8 to 3.3 V only. 5 V hosts need a level shifter
- models: A and B, same function, different printed names and header order
- header (4 pin, 2.54 mm, pin 1 = square pad): model A 1 = 3V3, 2 = SCL, 3 = SDA, 4 = INT; model B 1 = SCL, 2 = SDA, 3 = INT, 4 = 3V3. INT is open drain. No GND pin
- pads model A: BAT+, BAT- = cell side; PACK+, PACK- = charger side
- pads model B: B+, B- = cell side; P+, P- = charger side
- pad size: plated through-hole, 1.8 mm pad, 1.2 mm hole
- name clash: many charger modules print B+ / B- on their own battery pads. Module B+ goes to PACK+ (P+), module B- to PACK- (P-) of the SG-B1
- placement: in series with the cell negative lead, between cell and charger / protection module (cell side)
- host_ground: PACK- (P-) pad. Never BAT- (B-), that is the cell negative: it bypasses the protection switches of the charger / protection module
- pull-ups: on board, powered from header pin 3V3 through a pull-up jumper (closed by default)
- current scaling: not final. The library has no setting yet for the current sensor of the planned board; expect current and capacity at about half of the real value and an unusable state of charge until it is added
- max current: not rated yet. reverse-polarity protection: none

## Configuration (what the user must set)
The gauge keeps settings in volatile memory; `begin(cfg)` writes them at every boot. It never programs one-time memory.

| SiegoriaGaugeConfig field | default | must set? |
|---|---|---|
| designCapacity_mAh | none | **yes**, your cell's rated capacity |
| designEnergy_mWh | 0 (= capacity x nominal voltage) | optional |
| designVoltage_mV | 3700 | set 3850 for high-voltage (LiHV) cells |
| terminateVoltage_mV | 3000 | 0 % point; keep >= 2800 for cell life |
| taperCurrent_mA | 100 | match your charger's termination current |

## Wiring (ESP32-S3 example)
3V3 -> 3V3, SCL -> GPIO9, SDA -> GPIO8, INT -> GPIO4 (optional), host GND -> PACK- (P-) pad. Example: `examples/BasicSoC`.

## Troubleshooting
- No ACK at 0x55: host GND not connected to PACK- (P-); 3V3 pin not powered (no pull-ups, jumper closed); cell below about 2.5 V.
- Capacity back to 3000 mAh: the gauge lost power. Call `begin()` again (do it at every boot).
- Current sign inverted: module wired the wrong way round (PACK- / P- must face the charger module, BAT- / B- the cell).
- State of charge jumps at first use: normal until one full charge cycle.
- Everything here is untested on a built board unless stated otherwise.
