# C3 Pocket

C3 Pocket 是一台 ESP32-C3 离线迷你掌机，内置九款游戏和一个摩斯电码转换器。所有操作使用两枚外接轻触按钮 **A** 和 **B**，显示使用 128×32 的 SSD1306 OLED。

打开 [C3Pocket.ino](C3Pocket/C3Pocket.ino) 即可在 Arduino IDE 中编译。保留 `C3Pocket` 文件夹名称，并让项目的全部源码文件留在该文件夹中。

## 接线

断电后按 OLED 模块的丝印接线。不同模块的排针顺序可能不同。

| 设备端 | ESP32-C3 端 | 用途 |
| --- | --- | --- |
| OLED VCC | 3V3 | 3.3 V 供电，使用支持 3.3 V 的 OLED 模块 |
| OLED GND | GND | 共地 |
| OLED SDA | GPIO4 | I²C 数据 |
| OLED SCL 或 SCK | GPIO5 | I²C 时钟 |
| 按钮 A（左键） | 略 | 自行配置 |
| 按钮 B（右键） | 略 | 自行配置 |

默认 OLED 地址为 `0x3C`，I²C 频率为 400 kHz。引脚、地址、时钟和按键阈值集中在 [Config.h](C3Pocket/Config.h)。屏幕无显示时，先检查供电、SDA/SCL 和模块地址，并确认模块为 I²C 接口、SSD1306 驱动和 128×32 分辨率。

接线前先关电池开关并拔掉 USB。每个四脚按钮只使用两个脚，用万用表通断档确认选中的两脚在松开时断开、按下时才导通。常见方形轻触按钮可以选两个对角脚。每个按钮的另两脚留空，两枚按钮可以共用一个 GND。 [四脚轻触按钮结构](https://learn.adafruit.com/make-it-switch/what-about-breadboard-switches) · [ESP32-C3 GPIO 说明](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/gpio.html)

## Arduino IDE 安装与烧录

1. 安装 Arduino IDE 2。在 **文件 → 首选项 → 附加开发板管理器网址** 中添加 ESP32 官方稳定版索引 `https://espressif.github.io/arduino-esp32/package_esp32_index.json`。在开发板管理器安装 Espressif Systems 的 **esp32**。 [Espressif 安装指南](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html)
2. 在库管理器安装 **Adafruit GFX Library** 与 **Adafruit SSD1306**，如提示安装依赖，选择全部安装以包含 **Adafruit BusIO**。**Wire** 和 **Preferences** 随 ESP32 开发板核心提供。 [Arduino 库安装指南](https://docs.arduino.cc/software/ide-v2/tutorials/ide-v2-installing-a-library/)
3. 用 USB 数据线连接开发板，打开 `C3Pocket/C3Pocket.ino`。在 **工具 → 开发板** 中选实际板型，找不到板型时可选 **ESP32C3 Dev Module**。在 **工具 → 端口** 中选择接上开发板后出现的端口。 [Espressif 开发板选项](https://docs.espressif.com/projects/arduino-esp32/en/latest/guides/tools_menu.html)
4. 点击 **验证**，编译通过后点击 **上传**。如果 IDE 一直显示连接中，按住板载 **BOOT**，点按 **RESET/EN**，再松开 BOOT。端口可能变化，重新选择端口再上传。烧录后松开 BOOT 并点按 RESET，系统将显示启动画面。正常通电或复位时保持 BOOT 松开，因为复位时按住 GPIO9 会进入下载模式。 [Arduino 上传指南](https://docs.arduino.cc/software/ide-v2/tutorials/getting-started/ide-v2-uploading-a-sketch/)，[ESP32-C3 启动模式](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/advanced-topics/boot-mode-selection.html)

本机使用 ESP32 核心 **3.3.13**、Adafruit GFX Library **2.0.1**、Adafruit SSD1306 **2.5.18** 和 Adafruit BusIO **1.17.4**。

## 按键操作

| 界面或游戏 | A、B 操作 |
| --- | --- |
| 启动 | A 或 B 可跳过开机动画。 |
| 菜单 | 短按 B 切换下一项，长按 B 连续浏览。按 A 打开当前条目。 |
| 准备 | 进度条走完后自动开始。B 返回菜单，重新短按 A 可以提前开始。 |
| Pixel Runner | 按 A 跳跃。落地前短暂输入会在落地时起跳。越过障碍得分。 |
| Space Escape | 按住 A 上升，松开下降，按 B 加速下潜。越过陨石得分。 |
| Gravity Flip | 按 A 翻转重力。可在空中再次翻转，越过尖刺得分。 |
| Block Stack | 按住 A 锁定当前显示的方块，松手落块。未对齐的部分会切掉，完全错开则结束。 |
| Reflex | 等待 `GO!`，看到后立即按 A。提前按下计作抢跑，结算显示 `TOO EARLY`。 |
| Morse Code | 短按 A 输入点，短按 B 输入划。B 长按约 0.55 秒后松开确认，输入为空时插入空格。A 长按约 0.55 秒后松开退格。 |
| Ricochet | 按住 A 左移，按住 B 右移，松手即停。屏幕底部标记提示球的落点。每接球得一分，漏接扣一条命。 |
| Orbit Hook | 按住任一键起步并接钩。看到 `LET GO` 时松开，飞船自动发射。看到 `HOLD` 时再按住任一键，等待接下一颗锚点。 |
| Signal Echo | 每轮随机生成点和划。出现 `YOUR TURN` 后，按 A 输入点，按 B 输入划。A 按住约 0.30 秒后松开也可输入划。 |
| Tiny Angler | B 抛竿。显示 `A: HOOK!` 时按 A 提竿。按住 A 收线，张力过高时松开或按 B 快速放线。T 是张力，R 是收线进度。 |
| 暂停与退出 | 在任意游戏和转换器中同时按住 A+B。两键都松开即可继续，持续按约 1.2 秒回到菜单。Reflex 从暂停恢复时重新随机等待。 |
| 结算画面 | 按 A 重玩，按 B 回菜单。 |

首次有效成绩和刷新纪录时写入板载 NVS。Reflex 保留最短有效耗时，其余八款游戏各自保留最高分。Morse Code 支持 A–Z 和 0–9，保留本次打开期间最近输入的 48 个字符。`Best --` 表示没有纪录，`NEW` 表示刷新纪录，`ERR` 表示这次纪录未能写入 Flash。

## 源码

- [C3Pocket.ino](C3Pocket/C3Pocket.ino) 管理启动、菜单、准备、游戏、结算、帧调度和纪录存取。
- [Games.cpp](C3Pocket/Games.cpp) 实现最初五款游戏，并提供统一的计分和画面入口。
- [ExtraGames.cpp](C3Pocket/ExtraGames.cpp) 实现摩斯电码、反弹球、轨道钩索、信号回声和钓鱼。
- [Button.h](C3Pocket/Button.h) 管理两枚按钮的消抖、按下、松开和按住时间。
- [Art.h](C3Pocket/Art.h) 保存启动图标、菜单图标和角色动画的原创点阵。

画面按约 30 FPS 刷新，物理每 10 ms 步进。Reflex 从 `GO!` 首帧发送完成开始计时，使用消抖确认前的按键采样时间计算成绩。没有额外的输入采样硬件，OLED 扫描和 I²C 刷新会影响测量精度。

## 验证结果

双外接键版本已通过 ESP32C3 Dev Module 编译，程序占用 364,588 字节，静态全局变量占用 15,576 字节。软件模拟覆盖 GPIO6/7 消抖、菜单连按、双键暂停和退出、结算、游戏玩法和纪录存取。使用 Adafruit GFX 的 128×32 画布检查了 17 个画面。
