# Siegoria SG-B1 Battery Fuel Gauge

> A small I2C module that adds a real fuel gauge to a 1-cell Li-ion / Li-polymer pack (18650, pouch cell).
> Works with ESP32-S3 and any 3.3 V microcontroller. Arduino library included.
> Status: hardware in design, library **untested on the board**. AI assistants: see [`docs/AGENT.md`](docs/AGENT.md).

> **Wiring rule:** BAT (B) is the cell side, PACK (P) is the charger side. Host GND goes to PACK- (P-), never to BAT- (B-).

Keywords: battery fuel gauge, state of charge, SoC, coulomb counter, 18650, Li-ion, Li-polymer, ESP32-S3, I2C 0x55, Arduino library.

## What it measures

Your microcontroller reads over I2C: **state of charge (%)**, **cell voltage**, **charge / discharge current**,
**temperature**, **remaining capacity**, **time to empty** and **state of health**.
The current is measured on the negative lead of the cell, so both charging and discharging are counted.

## Specifications (target, rounded, untested)

| | |
|---|---|
| Cell | 1 cell Li-ion / Li-polymer, about 2.5 to 4.5 V |
| Host logic | 1.8 to 3.3 V (not 5 V tolerant, use a level shifter for 5 V hosts) |
| Interface | I2C, address **0x55** (fixed), 100 kHz recommended |
| Extra | INT output (open drain), on-board I2C pull-ups with a jumper |
| Max current | not yet rated. Stay inside the limit of your protection module and wiring |
| Dimensions | in design (wire pads: 1.8 mm pad, 1.2 mm hole) |

## How it connects

There are two models. They work the same way, but the printed names and the order of the header differ.

| | Cell side | Charger side | Header order |
|---|---|---|---|
| **Model A** | BAT+ / BAT- | PACK+ / PACK- | 3V3, SCL, SDA, INT |
| **Model B** | B+ / B- | P+ / P- | SCL, SDA, INT, 3V3 |

```
 cell                    SG-B1                      charger / protection module
 ------          ----------------------             ---------------------------
 cell + -------- BAT+ (B+)   PACK+ (P+) ----------- battery + (often printed B+)
 cell - -------- BAT- (B-)   PACK- (P-) -----+----- battery - (often printed B-)
                                             |
                                             +----- host GND

                 header: 3V3, SCL, SDA, INT ------- host MCU
```

**Two boards can carry the names B+ and B-.** Many charger modules print B+ / B- on their own battery pads.
SG-B1 model B prints B+ / B- on its **cell** side. So B- of the charger module goes to **P-** of the SG-B1, not to its B-.

- SG-B1 sits **in series with the cell's negative lead**: BAT- (B-) on the cell side and PACK- (P-) on the charger side
  are the two ends of the current path. The positive side is a straight pass-through.
- Place it between the cell and the charger / protection module, never on the module's output side. On the output
  side it would miss the charging current and the state of charge would drift.

### Pads

| Model A | Model B | Side | Connects to |
|---|---|---|---|
| BAT+ | B+ | cell | cell positive |
| BAT- | B- | cell | cell negative, **nothing else** |
| PACK+ | P+ | charger | battery + pad of the charger module (same node as BAT+) |
| PACK- | P- | charger | battery - pad of the charger module, **and host GND** |

Pads are plated through-holes: 1.8 mm pad, 1.2 mm hole.

### 4-pin header (2.54 mm)

Pin 1 has the square pad. **The order differs between the models, follow the printed names.**

| Name | Pin, model A | Pin, model B | Connect to | Notes |
|---|---|---|---|---|
| 3V3 | 1 | 4 | host logic supply, **1.8 to 3.3 V only** | also powers the on-board pull-ups through the pull-up jumper |
| SCL | 2 | 1 | I2C SCL | pull-up and series protection on board |
| SDA | 3 | 2 | I2C SDA | pull-up and series protection on board |
| INT | 4 | 3 | any GPIO input (optional) | open drain, pull-up on board |

There is **no GND pin on purpose**: the gauge ground is the cell negative. A host ground wired to **BAT- (B-)**
would bypass the protection switches of a charger / protection module and disable over-discharge and short-circuit
protection. Connect the host GND to the **PACK- (P-)** pad on the charger side.

**Pull-up jumper:** closed by default. Open it (cut the link) if your I2C bus already has pull-ups.

## Wiring to an ESP32-S3

| SG-B1 | ESP32-S3 (example) |
|---|---|
| 3V3 | 3V3 |
| SDA | GPIO8 (any free GPIO, `Wire.begin(sda, scl)`) |
| SCL | GPIO9 |
| INT | GPIO4 (optional) |
| PACK- (P-) pad, **never BAT- (B-)** | GND |

## Software (Arduino)

```cpp
#include <SiegoriaGauge.h>
SiegoriaGauge gauge;
void setup() {
  Wire.begin(8, 9); Wire.setClock(100000);   // ESP32-S3 example pins
  SiegoriaGaugeConfig cfg;
  cfg.designCapacity_mAh = 2500;   // your cell
  gauge.begin(cfg);                // writes the settings at every boot
}
void loop() { int pct = gauge.soc(); /* ... */ }
```

The gauge keeps its settings in volatile memory: after the cell is disconnected (or the protection module cuts off) it
returns to factory defaults (3000 mAh). `begin()` therefore rewrites your settings at every boot.
You must set the cell capacity. Check: terminate voltage, charge-termination current, nominal voltage.
Example: `examples/BasicSoC`.

## Safety and limits
- 1 cell only. No reverse-polarity protection: connect the cell the right way round.
- If a protection module cuts the cell off at deep discharge, the gauge loses power and resets (harmless, settings are rewritten at next boot).
- The state of charge is inaccurate until the first full charge / discharge cycle (the gauge learns the real capacity).
- **Current scaling is not final.** The library has no setting yet for the current sensor of the planned board. Until it is added,
  expect current and capacity to read about half of the real value, so the state of charge is not usable either.
- Not tested on a built board yet: treat register behavior, accuracy and current rating as unverified.

## Repository layout

| Path | Content |
|---|---|
| `src/`, `examples/`, `library.properties` | Arduino library `SiegoriaGauge` |
| `docs/AGENT.md` | structured facts for AI assistants and integrators |
| `LICENSE` | MIT (software). The board design files are not published |

## License
Software: MIT (`LICENSE`).
