# SR\-EPD3\.7\-480X720 · User guide

**English** · [简体中文](guide_CN.md) · [Product home](../README.md) · [Downloads](downloads.md)

## Getting started

1. Set BS0 low for 4\-wire SPI or high for 3\-wire, 9\-bit SPI\. CSB and RST\_N are active low; DC high selects data and DC low selects commands\. [\[15\]](SR_T037A02_SR_EN.pdf)
2. If using the example, check or adapt pin\_map\.h to match your hardware\. The example’s default host GPIOs are SDA 15, CLK 16, CS 12, DC 13, RST 14, and BUSY 11\. [\[10\]](../software/examples/README.md) [\[7\]](../software/examples/esp32s3-jd7601-spi-bringup/main/pin_map.h)
3. Run the example after confirming compatibility and wiring\. It initializes the panel, fills it with green, displays six color bars, then puts the panel into deep sleep\. [\[6\]](../software/examples/esp32s3-jd7601-spi-bringup/main/main.c) [\[9\]](../software/examples/esp32s3-jd7601-spi-bringup/main/screen_driver/screen_driver.h)
4. During use, refresh the display once every 24 hours as recommended\. [\[16\]](SR_T037A02CN.pdf)

## Usage notes

- Keep VDD within 2\.4–3\.6 V during normal operation\. Do not use the absolute maximum ratings as operating conditions\. [\[15\]](SR_T037A02_SR_EN.pdf)
- Wire the module using the mechanical drawing and 32\-pin terminal tables, not the original block diagram’s 24\-pin label\. Confirm the rail aliases for pins 17–19 before wiring\. [\[15\]](SR_T037A02_SR_EN.pdf)
- Before using the reference booster circuit, confirm it applies to the module’s drive IC and verify the intended L1 inductor\. The specification lists L1 as 47 μH but gives two reference part numbers\. [\[15\]](SR_T037A02_SR_EN.pdf)
- When designing the mechanical stack, use the drawing tolerances and confirm which layers the thickness includes\. Do not rely on nominal thickness alone\. [\[15\]](SR_T037A02_SR_EN.pdf)
- Do not assume pixel\-level display quality across the full operating temperature range\. Pixel\-level quality is specified only from 0 to 35 °C; only barcode readability is specified from 35 to 40 °C\. [\[16\]](SR_T037A02CN.pdf)
- The 50–60 °C range in the transport note exceeds the tabulated transport limits\. Confirm applicability before using that condition\. [\[16\]](SR_T037A02CN.pdf)
