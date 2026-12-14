# SR\-EPD3\.7\-480X720 · User guide

**English** · [简体中文](guide_CN.md) · [Product home](../README.md) · [Downloads](downloads.md)

## Choose an ESP32-S3 example

Check the panel and adapter revision first. The [module specification table](../README.md) lists IST7601. Both examples target JD7601. Confirm the controller and initialization sequence with the panel supplier before connecting hardware.

| Project | What to expect | Pin definitions |
| --- | --- | --- |
| [Panel bring-up](../software/examples/esp32s3-jd7601-spi-bringup/) | Fills the screen green, draws six color bars, then puts the panel to sleep. | [pin_map.h](../software/examples/esp32s3-jd7601-spi-bringup/main/pin_map.h) |
| [Six-color rendering and PC preview](../software/examples/epd37-jd7601/README_EN.md) | Generates a test pattern, refreshes once and switches off the panel rail. The host tools compare 15 styles. | [board_pins.h](../software/examples/epd37-jd7601/components/epd37/board_pins.h) |

### Default GPIO assignments

| Project | DIN / MOSI | CLK | CS | D/C | RST | BUSY | CS-S | PWR_N |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- | --- |
| Panel bring-up | 15 | 16 | 12 | 13 | 14 | 11 | Unused | Unused |
| Six-color rendering (PCB20261113) | 7 | 6 | 5 | 16 | 15 | 4 | 17, held high during use | 18, active low |

1. The numbers are ESP32-S3 GPIOs. Match the selected header to your wiring before switching projects. The rendering example also configures GPIO17 and GPIO18. Check for conflicts. GPIO18 controls an external switch. Use the dedicated panel supply circuit to power the display.
2. Both projects use a separate D/C line. Set BS0 low for 4-wire SPI. CSB and RST_N are active low. D/C selects data when high and commands when low. Setting BS0 high selects 3-wire, 9-bit SPI and requires software changes. [Module specification](SR_T037A02_SR_EN.pdf)
3. Build from the chosen project directory. You can also [preview the styles on a PC](../software/examples/epd37-jd7601/README_EN.md#host) without connecting a display.
4. The [Chinese specification](SR_T037A02CN.pdf) recommends refreshing the panel once every 24 hours during use.

## Usage notes

- Keep VDD within 2\.4–3\.6 V during normal operation\. Do not use the absolute maximum ratings as operating conditions\. [\[15\]](SR_T037A02_SR_EN.pdf)
- Wire the module using the mechanical drawing and 32\-pin terminal tables, not the original block diagram’s 24\-pin label\. Confirm the rail aliases for pins 17–19 before wiring\. [\[15\]](SR_T037A02_SR_EN.pdf)
- Before using the reference booster circuit, confirm it applies to the module’s drive IC and verify the intended L1 inductor\. The specification lists L1 as 47 μH but gives two reference part numbers\. [\[15\]](SR_T037A02_SR_EN.pdf)
- When designing the mechanical stack, use the drawing tolerances and confirm which layers the thickness includes\. Do not rely on nominal thickness alone\. [\[15\]](SR_T037A02_SR_EN.pdf)
- Do not assume pixel\-level display quality across the full operating temperature range\. Pixel\-level quality is specified only from 0 to 35 °C; only barcode readability is specified from 35 to 40 °C\. [\[16\]](SR_T037A02CN.pdf)
- The 50–60 °C range in the transport note exceeds the tabulated transport limits\. Confirm applicability before using that condition\. [\[16\]](SR_T037A02CN.pdf)
