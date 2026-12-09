# SR\-EPD3\.7\-480X720 · 使用说明

[English](guide.md) · **简体中文** · [产品主页](../README_CN.md) · [资料下载](downloads_CN.md)

## 快速开始

1. 将 BS0 置低可选用 4 线 SPI，置高可选用 3 线 9 位 SPI。CSB 和 RST\_N 均为低电平有效；DC 高电平选数据，低电平选命令。 [\[15\]](SR_T037A02_SR_EN.pdf)
2. 若使用该例程，请按实际硬件核对或修改 pin\_map\.h。例程默认的主控 GPIO 为 SDA 15、CLK 16、CS 12、DC 13、RST 14、BUSY 11。 [\[10\]](../software/examples/README.md) [\[7\]](../software/examples/esp32s3-jd7601-spi-bringup/main/pin_map.h)
3. 确认兼容性和接线后运行例程。程序初始化屏幕，先整屏填绿，再显示六色色条，最后让屏幕进入深度睡眠。 [\[6\]](../software/examples/esp32s3-jd7601-spi-bringup/main/main.c) [\[9\]](../software/examples/esp32s3-jd7601-spi-bringup/main/screen_driver/screen_driver.h)
4. 使用中建议每 24 小时刷新一次屏幕。 [\[16\]](SR_T037A02CN.pdf)

## 使用注意事项

- 正常工作时，将 VDD 保持在 2\.4–3\.6 V。不要将绝对最大额定值当作工作条件。 [\[15\]](SR_T037A02_SR_EN.pdf)
- 接线以机械图和 32 针引脚表为准，不要使用原框图中的 24 针标注。连接前确认第 17–19 脚的电压轨别名。 [\[15\]](SR_T037A02_SR_EN.pdf)
- 采用参考升压电路前，确认它适用于模组的驱动 IC，并核对所需的 L1 电感。规格书将 L1 标为 47 μH，但列出了两个参考料号。 [\[15\]](SR_T037A02_SR_EN.pdf)
- 设计结构叠层时，使用机械图公差并确认厚度所包含的层，不要仅按标称厚度设计。 [\[15\]](SR_T037A02_SR_EN.pdf)
- 不要将整个工作温度范围视为像素级显示质量的保证。像素级显示质量仅在 0–35 °C 范围内有规定；35–40 °C 范围内仅规定条码可读性。 [\[16\]](SR_T037A02CN.pdf)
- 运输说明中的 50–60 °C 温区超出运输条件表；采用该条件前须确认其适用性。 [\[16\]](SR_T037A02CN.pdf)
