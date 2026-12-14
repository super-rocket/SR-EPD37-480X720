# 3.7 英寸六色墨水屏 · EPD037A02 / JD7601

**简体中文** · [English](README_EN.md) · [两套示例接线对照](../../../docs/guide_CN.md) · [电脑预览](#host)

ESP32-S3 开机后生成一张 **480 × 720** 测试图，将 RGB888 转成六色画面，全刷一次后关闭屏幕供电。默认使用 Natural，无需 TF 卡、网络或外部图片。也可以先在电脑上对比 15 种风格，再把选中的画面嵌入固件。

| 00 · Natural 默认渲染 | 10 · Clean 直接选色 | 13 · Ordered 有序抖动 |
| :---: | :---: | :---: |
| ![Natural 的灰阶和渐变](docs/00-Natural.png) | ![Clean 的纯色色块](docs/10-Clean.png) | ![Ordered 的规则网点](docs/13-Ordered.png) |

三张图来自同一张[内置测试图](main/pattern.h)。电脑端按行帧中的色码逐像素生成预览，点击图片可查看原始分辨率。实屏颜色受墨水和环境光影响。

> **接屏前请核对型号。** 本工程依据 EPD037A02 / JD7601 编写。[仓库规格表](../../../README_CN.md) 标注 IST7601，请先确认手上屏幕的控制器、初始化命令和转接板接线。

| 需要做什么 | 从这里开始 |
| --- | --- |
| 接屏或修改引脚 | [接线定义](components/epd37/board_pins.h) · [驱动实现](components/epd37/epd37.c) |
| 移植色彩算法 | 复制 [image_style](components/image_style) 中所有 7 个 `.c`、`.h` 文件，保留查找表 |
| 将行帧转成屏幕发送顺序 | [epd37_raster.c](components/epd37/epd37_raster.c) |
| ESP32-S3 运行示例 | [main.c](main/main.c) · [测试图](main/pattern.h) |
| 电脑离线生成帧文件 | [host](host) · [离线像素查看器生成脚本](tools/make_viewer.py) |
| 接入 JPEG 解码 | [可选组件](extras/epd37_jpeg) |

## 1 · 接线与运行

从仓库根目录进入本工程。下文的编译、烧录和电脑预览命令都从这里运行。

```sh
cd software/examples/epd37-jd7601
```

默认采用相框主板 PCB20261113，使用带独立 D/C 的 4 线 SPI。屏幕通过对应的供电和升压转接板连接。GPIO18 控制低有效的电源开关，不能直接用它给屏幕供电。

| 信号 | ESP32-S3 GPIO | 用途 |
| --- | ---: | --- |
| BUSY | 4 | 低电平忙 |
| CS / CS-M | 5 | 主片选，硬件控制 |
| CLK | 6 | SPI2 时钟，模式 0，2 MHz |
| DIN / MOSI | 7 | 单向数据，无 MISO |
| RST | 15 | 复位 |
| D/C | 16 | 低为命令，高为数据 |
| CS-S | 17 | 主板预留，本屏工作时保持高 |
| PWR_N | 18 | 外部电源开关，拉低上电 |

在 ESP-IDF 5.4.1 环境中编译。默认配置使用 8 MB Flash、八线 80 MHz PSRAM。接其他开发板时，请先核对 GPIO17、GPIO18、供电开关极性及 PSRAM 类型。

```sh
idf.py build
```

本例使用默认开发分区表。请在适配的开发板上测试，将 `COM7` 换为实际串口。量产设备应沿用原有签名和分区流程。

```sh
idf.py -p COM7 flash monitor
```

默认画面由上至下依次为方向标记、六色色块、灰阶、渐变和黑白细节。修改 `main/main.c` 的 `DEMO_STYLE` 可以切换算法。嵌入自定义画面的步骤见[电脑预览](#host)。

**`*.wire.bin` 是画面数据，不可作为固件烧录。** 两种帧长度相同，仅靠文件大小无法判断字节顺序。

### 首次运行检查

| 现象 | 检查方法 |
| --- | --- |
| 屏幕显示测试图后不再变化 | 这是单次全刷示例。左上角有黑色 L，底部为黑白棋盘格。串口正常结束时打印 `Refresh sequence finished`。 |
| 串口提示 `RGB rendering requires PSRAM` | 核对模组是否带 PSRAM，并检查 `sdkconfig` 中的 PSRAM 模式与频率。 |
| 串口提示 `BUSY remains LOW` 或 `No BUSY low observed during refresh` | 查看日志中的阶段名，检查 GPIO4、排线和电源开关。若未检测到 BUSY 拉低，即使打印了结束日志，也应检查实物是否刷新。 |
| 修改 `DEMO_STYLE` 后画面不变 | 检查 `main/panel.bin` 是否存在。嵌入帧会跳过板上渲染，移出文件后执行 `idf.py reconfigure build` 并重新烧录。 |

## 2 · 两种帧与 API

| 数据 | 字节数 | 排列方式 | 对应接口 |
| --- | ---: | --- | --- |
| `input.rgb` | 1,036,800 | 无头 RGB888，左上起按行，每行 1,440 字节 | `image_style_render` 输入 |
| `*.row.bin` | 172,800 | 行优先，每行 240 字节，偶数 X 在高四位 | `epd_display(row)` |
| `*.wire.bin` | 172,800 | X 从 0 到 479，每列从 Y=719 到 0，每列 360 字节 | `epd37_show(wire, EPD37_FRAME_BYTES)` |

色码为黑 0、白 1、黄 2、红 3、蓝 5、绿 6。每字节装两个像素。屏幕帧首字节高四位为左下角 (0,719)，低四位为 (0,718)。转换前后坐标不变。

- 首次显示前调用 `epd_bus_init()` 或 `epd37_init()`。同一时刻只由一个任务使用该驱动及 SPI2。驱动不提供跨任务锁。
- 使用行帧时，`epd_display` 在 PSRAM 临时申请一份发送帧并自动调用 `epd37_raster_to_wire`。自行转换时，两块缓冲必须独立且不重叠。已转换的数据直接交给 `epd37_show`，只转换一次。
- 示例先在 PSRAM 申请 RGB、行帧和 17,424 字节工作区，合计 1,227,024 字节。渲染完成即释放 RGB 和工作区，再申请发送帧。驱动保留 4,096 字节内部 DMA 中转区，一帧分 43 次传输。上述数值不含系统、SPI 驱动和分配器开销。
- 内存紧张时可用 `image_style_render_rows`。供行回调要能按请求返回上一行、当前行和下一行，三行指针需一直有效至该输出行处理完成。边界行可能重复请求。
- 屏幕信号先设为高阻，上电等待 150 ms 后配置 SPI。复位、写入准备、上电和下电各最多等待 60 秒，刷新最多等待 180 秒。结束时释放 SPI、隔离信号并关闭屏电源。如日志显示刷新期间未观察到 BUSY 低电平，仍需检查实物、排线和供电。

<a id="host"></a>

## 3 · 在电脑上生成与检查输出

使用 GCC、CMake 3.20 或更高版本、Ninja 和 Python 3 即可运行以下命令。电脑端无需安装 ESP-IDF。

```powershell
cmake -S host -B build-host -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-host
ctest --test-dir build-host --output-on-failure
python tools/make_viewer.py build-host/test-output
```

测试生成 `build-host/test-output/input.rgb` 和 15 对 `.row.bin`、`.wire.bin`。双击同目录的 `viewer.html` 可以离线并排查看两种风格。查看器直接读行帧色码并以标准六色展示，实际墨水颜色随屏幕和光照变化。

**将预览结果送到屏幕。** 例如，选中 Ordered 后，用 PowerShell 将发送帧复制到 `main`，再通过 ESP-IDF 编译和烧录。若已有 `main/panel.bin`，请先备份。

```powershell
Copy-Item build-host/test-output/13-Ordered.wire.bin main/panel.bin
idf.py reconfigure build
idf.py -p COM7 flash monitor
```

**处理自己的图片。** 先校正方向并裁切为 480 × 720，再导出无文件头、无填充的 RGB888。以下示例用风格 0 处理 `my.rgb`，省略末尾的 0 会生成所有风格。工具在当前目录写入同名结果，请使用独立输出目录。

```powershell
New-Item -ItemType Directory -Force out
Set-Location out
../build-host/epd37_render.exe ../my.rgb 0
Set-Location ..
python tools/make_viewer.py out
```

`epd37_render` 不带参数时使用内置测试图。算法仅依赖标准 C 和数学库，建议使用 `-O2 -fno-fast-math -ffp-contract=off`。`host/esp_err.h` 仅供电脑测试使用。`tools/generate_style_lut.py` 用于重新生成查找表，常规编译不需要执行。

## 4 · 算法编号

编号来自 [image_style.h](components/image_style/image_style.h)，命令行和文件名从 0 开始。

| 编号 | 名称 | 主要处理 |
| ---: | --- | --- |
| 00 | Natural | 色域约束、近中性色处理、蛇形 Floyd–Steinberg 误差扩散 |
| 01 | Vivid | 提高饱和度和对比度 |
| 02 | Soft | 降低对比度和饱和度，略提亮 |
| 03 | Poster | 邻域均值和分区选色 |
| 04 | Mono | 黑白灰阶扩散 |
| 05 | Retro | 暖色调映射 |
| 06 | Rich | 强化饱和色 |
| 07 | Perceptual | Oklab 色差选色 |
| 08 | Stucki | Stucki 扩散核 |
| 09 | Atkinson | Atkinson 扩散核 |
| 10 | Clean | 最近色直接量化 |
| 11 | Smooth | 边缘感知平滑与弱扩散 |
| 12 | EdgeClean | 平坦区域减少扩散 |
| 13 | Ordered | 4 × 4 有序抖动 |
| 14 | Solid | 中值滤波与色块量化 |

## 5 · 可选 JPEG 输入

将整个 `extras/epd37_jpeg` 目录复制到 `components/epd37_jpeg`，在 `main/CMakeLists.txt` 的 `REQUIRES` 列表加入 `epd37_jpeg` 后运行 `idf.py reconfigure build`。首次构建由 IDF 组件管理器获取 `espressif/esp_jpeg 1.3.1`。

在应用中用 `epd37_decode_jpeg(jpeg, length, &rgb)` 取代示例的 RGB 分配和 `pattern_fill`。输入为已经处理好方向的 480 × 720 基线 JPEG，最大 512 KiB。成功后将 RGB 交给 `image_style_render`，用完以 `heap_caps_free(rgb)` 释放。组件不负责裁切和缩放。

## 6 · 来源与验证

本快照基于相框工程提交 `54ed51bceea5106ce74c612ecf92a06bee5318a2` 的 3.7 英寸实现。独立版保留屏幕协议和六色算法，去除了产品网络、配对、账户、存储、升级和任务调度。

原工程记录显示，默认示例与嵌入发送帧的示例均使用 ESP-IDF 5.4.1 编译过，可选 JPEG 组件也参加过构建。独立示例尚未上板实测。

电脑端用 GCC 14.2、CMake 和 Ninja 构建，5 项 CTest 测试全部通过。测试覆盖 15 种风格、整帧与按行输入、345,600 个像素的发送顺序、边界和参数错误。

驱动来源及许可范围见 [ATTRIBUTION.md](ATTRIBUTION.md)。
