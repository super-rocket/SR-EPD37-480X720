# 代码来源与许可

## 屏幕协议

Copyright (c) 2026 OSPTEK

`components/epd37/epd37.c` 的 JD7601 命令和 SPI 事务边界源自 [OSPTEK 的 3.7 英寸参考工程](https://gitee.com/osptek/epd-3.7-480x720-spi-jd7601)，版本 `12c6c90d4747a0fad438c92c34d9eb8cddc49c22`。参考目录为 `versions/EPD037A02/examples/esp32s3-epd-3.7-480x720-spi-jd7601-bringup/main/`，主要参考 `screen_driver/screen_driver.c`、`screen_driver.h` 和引脚定义。保留 [原项目驱动许可声明](components/epd37/LICENSE) 和 [Creative Commons 署名 4.0 国际许可链接](https://creativecommons.org/licenses/by/4.0/)。

相框工程移植到 ESP32-S3，加入分块 DMA、上电和断电顺序、BUSY 超时、错误返回和行帧接口。本独立版将电源控制集中到驱动内，移除了相框任务调度、统计、指示灯、提示音和 MCU 浅睡回调。改用 FreeRTOS 延时轮询，保留屏控制器休眠命令。

行列扫描顺序参考 HwzLoveDz 的 [控制器发送实现](https://github.com/HwzLoveDz/esp32-s31-eink-weather/blob/main/main/screen_driver.c#L313-L323) 和 [帧定义](https://github.com/HwzLoveDz/esp32-s31-eink-weather/blob/main/main/screen_driver.h#L27-L29)。相框工程的来源记录注明该参考项目采用 Apache-2.0。`epd37_raster.c/.h` 为相框工程独立实现。

## 六色算法

`components/image_style` 中 7 个 C 源文件与头文件取自 3.7 英寸相框工程，与 7.3 英寸相框共用实现。保留如下参考资料。

- Tanner Helland 的[抖动算法与扩散核说明](https://tannerhelland.com/2012/12/28/dithering-eleven-algorithms-source-code.html)。
- Björn Ottosson 的 [Oklab 矩阵与说明](https://bottosson.github.io/posts/oklab/)。
- 原工程记录还列出 [epdoptimize](https://github.com/paperlesspaper/epdoptimize) 的思路参考。本包不包含该库或其测色数据。

`tools/generate_style_lut.py` 按独立版目录调整了输出路径。可选的 JPEG 适配器从原工程 `photo_styles_prepare_jpeg` 提取，解码库由 ESP-IDF 组件管理器获取。本包不包含 ESP-IDF、第三方 JPEG 库、照片或原相框应用。

## 发布范围

本快照保留已有的许可声明。原工程未单独声明六色算法的开源许可。算法、独立示例和工具的再分发与修改授权需由权利人另行明确。
