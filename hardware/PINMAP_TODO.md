# Pin Map To Decide

These pins are placeholders. Do not spin a PCB until the actual camera,
display, charger, and touch datasheets are confirmed.

## Reader ESP32-S3

| Function | Placeholder | Notes |
|---|---:|---|
| UART to display TX | GPIO17 | Reader TX to Display RX |
| UART to display RX | GPIO18 | Reader RX from Display TX |
| Status LED | GPIO2 | Dev-board safe default only |
| Camera XCLK | TBD | Route for DVP camera mezzanine |
| Camera PCLK | TBD | Route for DVP camera mezzanine |
| Camera VSYNC/HREF | TBD | Route for DVP camera mezzanine |
| Camera D0-D7 | TBD | Must match ESP camera peripheral constraints |
| Camera I2C SDA/SCL | TBD | Sensor SCCB/I2C, voltage-level plan needed |
| Illumination white LED PWM | TBD | Use LEDC into constant-current driver |
| Illumination red/green LED PWM | TBD | Use LEDC or LED driver |
| Illumination UV/violet LED PWM | TBD | Use LEDC into constant-current driver |
| Case/status LED data | TBD | WS2812/SK6812 or external RGB driver |
| Battery charger I2C SDA/SCL | TBD | BQ24296/BQ24297-style path suspected |
| Battery NTC/ADC | TBD | Protected 18650 pack with NTC expected |
| NFC UART/I2C | TBD | Optional cartridge metadata reader |
| Cartridge switch | TBD | Mechanical insert/eject switch expected |

## Display ESP32-S3

| Function | Placeholder | Notes |
|---|---:|---|
| UART from reader RX | GPIO18 | Display RX from Reader TX |
| UART to reader TX | GPIO17 | Display TX to Reader RX |
| Status LED | GPIO2 | Dev-board safe default only |
| TFT SPI SDA/SCK/CS | TBD | ST7701S 3SPI control |
| TFT RESET | TBD | Active-low reset |
| TFT RGB DB0-DB17 | TBD | 18-bit RGB data bus |
| TFT PCLK/DE/VSYNC/HSYNC | TBD | RGB timing signals |
| Touch I2C SDA/SCL | TBD | Route even if touch is not populated |
| Touch INT/RESET | TBD | Optional capacitive touch |
| Backlight PWM | TBD | Use LEDC into backlight driver |

## Known Component Candidates

| Area | Candidate | Confidence | Notes |
|---|---|---:|---|
| Main MCUs | 2x ESP32-S3-WROOM-1 | High | Confirmed across BOM and firmware analysis. |
| Display | QT021WVC02-B1323A / ER-TFT021-1 | High | ST7701S, 480x480, 3SPI+18RGB. |
| Camera | OV9281 | Medium | Firmware symbols name OV9281. |
| Camera alternative | Supertek SHWX01 / OV2686 family | Medium | BOM/drawing points this way. Verify physically. |
| Charger | BQ24296/BQ24297 family | Medium | Firmware names BQ24296; schematic not found. |
| Battery | 18650 3.7 V pack with PCM/NTC | High | Current BOM says 2600 mAh, older spec says 2000 mAh. |
| NFC | UART NFC reader | Medium | Firmware architecture suggests UART NFC. |

## Minimum Prototype Wiring

Reader `GPIO17` -> Display `GPIO18`
Reader `GPIO18` -> Display `GPIO17`
Reader GND -> Display GND

Do not route a production PCB until camera choice, display FPC pinout,
charger schematic, LED current drivers, and NFC/chassis constraints are
confirmed on physical parts.
