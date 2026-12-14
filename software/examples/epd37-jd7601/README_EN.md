# 3.7-inch six-color e-paper · EPD037A02 / JD7601

**English** · [简体中文](README.md) · [Compare example pinouts](../../../docs/guide.md) · [Preview on a PC](#host)

The ESP32-S3 generates a **480 × 720** RGB888 test pattern at boot, converts it to six colors, refreshes the panel once and turns off the panel supply. The default style is Natural. No network, storage card or input file is required.

| 00 · Natural | 10 · Clean | 13 · Ordered |
| :---: | :---: | :---: |
| ![Error diffusion](docs/00-Natural.png) | ![Nearest color](docs/10-Clean.png) | ![Ordered dithering](docs/13-Ordered.png) |

These previews show the exact color indices produced by the host renderer for the [same test pattern](main/pattern.h). The viewer uses ideal RGB colors. Physical inks and ambient light affect the appearance of the panel.

> **Check hardware compatibility first.** This project targets EPD037A02 / JD7601. The [repository specification table](../../../README.md) lists IST7601. Confirm your panel controller, initialization sequence and adapter wiring with the supplier.

Start in the repository root and enter this project before running any commands below.

```sh
cd software/examples/epd37-jd7601
```

## Wiring and first refresh

The default [pin assignments](components/epd37/board_pins.h) match PCB20261113. Use a compatible power and boost board. GPIO18 controls an external active-low power switch. Never power the panel directly from the GPIO.

| Signal | ESP32-S3 GPIO | Function |
| --- | ---: | --- |
| BUSY | 4 | Low while busy |
| CS / CS-M | 5 | Hardware chip select |
| CLK | 6 | SPI2, mode 0, 2 MHz |
| DIN / MOSI | 7 | Write only, no MISO |
| RST | 15 | Reset |
| D/C | 16 | Low for commands, high for data |
| CS-S | 17 | Reserved, driven high during use |
| PWR_N | 18 | Low enables the external panel supply |

Check GPIO17, GPIO18, switch polarity and PSRAM type before using a different board. [sdkconfig.defaults](sdkconfig.defaults) selects 8 MB flash and 80 MHz octal PSRAM. Use ESP-IDF 5.4.1 and replace `COM7` with your port. This example uses the development partition layout. Keep the original signing and partition process for production devices.

```sh
idf.py build
idf.py -p COM7 flash monitor
```

A black L in the top left marks orientation. Look for six color bars, a gray ramp, gradients and a checkerboard at the bottom. Change `DEMO_STYLE` in [main.c](main/main.c) to try another [style](components/image_style/image_style.h).

| Symptom | What to check |
| --- | --- |
| The image stays on screen | One refresh per boot is expected. Look for `Refresh sequence finished`. |
| `RGB rendering requires PSRAM` | Verify the module has PSRAM and check the mode and frequency in `sdkconfig`. |
| `BUSY remains LOW` or `No BUSY low observed during refresh` | Check the logged stage, GPIO4, the ribbon cable and panel power. Visually confirm the image even if the program reports completion. |
| Changing `DEMO_STYLE` has no effect | An embedded `main/panel.bin` bypasses rendering. Move it out of the project, run `idf.py reconfigure build` and flash again. |

<a id="host"></a>

## Render and preview on a PC

Use GCC, CMake 3.20 or later, Ninja and Python 3. The host build runs independently of ESP-IDF and the display.

```sh
cmake -S host -B build-host -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-host
ctest --test-dir build-host --output-on-failure
python tools/make_viewer.py build-host/test-output
```

Open `build-host/test-output/viewer.html` locally to compare any two of the 15 styles. The tests also write `input.rgb` and a pair of frame files per style. To display the Ordered result, back up any existing `main/panel.bin` and use PowerShell in an ESP-IDF environment.

```powershell
Copy-Item build-host/test-output/13-Ordered.wire.bin main/panel.bin
idf.py reconfigure build
idf.py -p COM7 flash monitor
```

**A `.wire.bin` file contains pixels. Never flash it directly as firmware.** Only use the wire-order file for `main/panel.bin`. Both frame layouts have the same size.

For your own image, orient and crop it to 480 × 720, then export raw RGB888 without a header or row padding. Run the following from the project directory in PowerShell. Omit the final `0` to produce all styles. Use a separate output directory for each image.

```powershell
New-Item -ItemType Directory -Force out
Set-Location out
../build-host/epd37_render.exe ../my.rgb 0
Set-Location ..
python tools/make_viewer.py out
```

On Linux, run `../build-host/epd37_render ../my.rgb 0` from the output directory.

## Frame formats and integration

| Data | Bytes | Layout | Consumer |
| --- | ---: | --- | --- |
| `input.rgb` | 1,036,800 | RGB888, top-left origin, 1,440 bytes per row | `image_style_render` |
| `*.row.bin` | 172,800 | 4 bpp, 240 bytes per row, even X in the high nibble | `epd_display(row)` |
| `*.wire.bin` | 172,800 | 4 bpp, columns left to right, bottom to top within each column | `epd37_show(wire, EPD37_FRAME_BYTES)` |

The six codes are black 0, white 1, yellow 2, red 3, blue 5 and green 6. The first wire byte holds (0,719) in the high nibble and (0,718) in the low nibble.

- Initialize once with `epd_bus_init()` or `epd37_init()`. Use a single task for the driver and SPI2. The driver has no inter-task lock.
- [epd_display](components/epd37/epd.c) allocates a temporary wire buffer in PSRAM and converts a row frame automatically. If using [epd37_raster_to_wire](components/epd37/epd37_raster.c) directly, use separate, non-overlapping buffers and pass the result straight to `epd37_show`.
- For low-memory rendering, [image_style_render_rows](components/image_style/image_style.h) accepts an RGB row provider. Keep the previous, current and next row available until the current output row is complete.
- For optional baseline JPEG input, copy [extras/epd37_jpeg](extras/epd37_jpeg) into `components/epd37_jpeg` and add `epd37_jpeg` to `REQUIRES` in [main/CMakeLists.txt](main/CMakeLists.txt). Run `idf.py reconfigure build`. The component manager fetches `espressif/esp_jpeg` 1.3.1. Call `epd37_decode_jpeg(jpeg, length, &rgb)` for an oriented 480 × 720 image up to 512 KiB. Render the returned RGB buffer and release it with `heap_caps_free(rgb)`.

## Verification and credits

All five host tests passed with GCC 14.2, CMake and Ninja. They cover 15 styles, full-frame and streamed inputs, all 345,600 pixel positions and invalid arguments. The original project records ESP-IDF 5.4.1 builds of the default and embedded-frame variants and a build including the JPEG adapter. The standalone example still needs an on-board test.

See [source and licensing notes](ATTRIBUTION.md) and the [driver license](components/epd37/LICENSE). The source notes distinguish the OSPTEK-derived driver from the rendering algorithms, examples and tools.
