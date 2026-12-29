# StickS3 Hardware Notes

## 已确认的 target

本项目只支持 M5Stack StickS3 / ESP32-S3。M5Stack 官方 StickS3 文档的
PlatformIO 示例明确给出：

```ini
[env:m5stack-sticks3]
platform = espressif32@6.12.0
board = esp32-s3-devkitc-1
framework = arduino
board_build.arduino.partitions = default_8MB.csv
board_build.arduino.memory_type = qio_opi
```

仓库的 `platformio.ini` 按该依据配置为唯一硬件 environment，没有加入
StickC、StickC Plus、StickC Plus2 或其他板卡。

StickS3 官方规格/PinMap 页面确认：

- SoC 为 ESP32-S3-PICO-1-N8R8，8 MB Flash、8 MB Octal PSRAM。
- 内置显示驱动为 ST7789P3。
- IMU 为 BMI270，地址 `0x68`，I2C 使用 G48/G47。
- KEY1/KEY2 对应 ESP32-S3 G11/G12；M5Unified 将 KEY1 映射为 `M5.BtnA`、KEY2 映射为 `M5.BtnB`。
- 官方 Arduino 文档说明按钮使用 M5Unified `Button_Class`，IMU 使用
  M5Unified `IMU_Class`，显示使用 M5GFX。

## Library 选择

初始依赖固定为官方仓库 tag：

```ini
M5Unified=https://github.com/m5stack/M5Unified.git#0.2.21
M5PM1=https://github.com/m5stack/M5PM1.git#1.0.7
```

`M5Unified` 的版本与 StickS3 文档要求的 `>=0.2.12` 对齐；`M5PM1` 是
StickS3 官方 PlatformIO 示例列出的电源管理依赖。版本固定用于减少后续
bring-up 时的漂移；升级必须单独验证。

参考：

- <https://docs.m5stack.com/en/core/StickS3>
- <https://docs.m5stack.com/en/arduino/m5sticks3/button>
- <https://docs.m5stack.com/en/arduino/m5sticks3/imu>
- <https://docs.m5stack.com/en/arduino/m5sticks3/display>
- <https://github.com/m5stack/M5Unified>
- <https://github.com/m5stack/M5PM1>

## 代码边界

`M5.begin()` 在 `hardware::Display::begin()` 中调用；之后：

- `StickS3Buttons::poll()` 调用 `M5.update()`，使用 `M5.BtnA.wasClicked()`、
  `M5.BtnB.wasClicked()` 和 hold API；初始化时显式设置
  M5Unified 的 10 ms debounce，不在业务层读 G11/G12。
- `StickS3Imu::read()` 使用 `M5.Imu.update()` 与 `getImuData()`，只输出
  `ImuSample`；PowerManager 在 Display Off 降低调用频率，Light Sleep 停止
  普通调用。
- `Display` 使用 `M5.Display` 的 `fillScreen`、`drawString`、`drawLine`、
  `setBrightness`、`sleep` 和 `wakeup`。
- `StickS3PowerController` 实现 `application::PowerHardware`：StickS3 BtnA
  GPIO11、BtnB GPIO12 以低电平触发 light-sleep wake，并封装 wake reason。
- `Esp32RandomProvider` 使用 `esp_random()`，不让 `random()` 散落在业务代码。
- `Esp32WifiManager` 实现 `application::WifiController` 接口：
  `WiFi.begin()` 非阻塞、`update(nowMs)` 轮询推进、15 秒超时；
  凭据来自编译期宏 `JINGGUA_WIFI_SSID` / `JINGGUA_WIFI_PASSWORD`，
  通过 `tools/wifi_credentials.py` extra_script 从环境变量注入。
- `StickS3AudioController` 实现 `application::AudioController` 接口：普通固件
  使用 M5Unified `Speaker_Class` 的 ES8311 TX 路径；声音 cue 由后台 task
  异步播放，且使用固定 channel 限制队列。硬件审计、codec 边界与真机矩阵见
  [`docs/audio-feedback.md`](audio-feedback.md)。

按钮的电气细节和 IMU 初始化交给官方库，避免重复猜测极性、寄存器或 I2C
初始化顺序。

## IMU 摇动检测

### V0.4 默认掌中版

起卦和掷筊共用 [`palm::Motion`](../src/palm/motion.cpp)。水平方向轻摇时，三轴加速度合成后的大小可能始终接近 1 g。掌中版同时检查两种动作，任一种成立就开始动画和声音反馈。

- **轻摇**　先取得静止样本。用时间常数 160 ms 的低通估计重力，从三轴加速度中减去估计值。动态加速度达到 0.23 g 或角速度达到 92°/秒时，分别在各自通道记录方向。同一通道需连续换向两次，每次夹角至少 120°，相邻计入的方向间隔 80–360 ms。平移时还会核对第三次动作在换向方向上的加速度分量，相对第一段动作前的重力估计值至少要有 0.12 g 的变化，以免把拿起后停手当成换向。
- **强摇**　保留双峰判定。500 ms 内两次达到 1.6 g 或 180°/秒，峰值相隔至少 80 ms，中间须回落到释放阈值。

识别后，合加速度偏离 1 g 不超过 0.16 g 且角速度不超过 40°/秒，连续保持 400 ms 才落定一次。轻摇触发时还要求动态加速度不超过 0.16 g，避免水平移动过程中提前落定。有效样本中断超过 150 ms 或按键接管时会取消手势。摇动强度影响动效与声音，卦象仍由硬件随机源生成。

在一台 StickS3 上试烧后，使用者确认轻摇手感改善。随后增加的拿放误触保护已通过模拟测试。仍需在真机上复测快速拿放，以及强摇触发后转为轻微水平摇动时会不会提前落定。请在 [#50](https://github.com/0verme/jinggua-pocket/issues/50) 跟踪这些场景。启动串口中的 `IMU=detected` 仅表示 M5Unified 识别到运动传感器。

### 旧版联网入口

`m5stack-sticks3-connected` 仍使用 `ShakeDetector`，输入为三轴加速度、三轴角速度和毫秒时间戳。

1. 加速度 magnitude 或角速度 magnitude 超过各自门限时记录一个峰值。
2. 峰值必须先回到释放门限以下，并满足最小峰间隔。
3. 在 detection window 内达到所需峰值数才产生一次 SHAKE。
4. 触发后进入 cooldown，避免一次摇动生成多个爻。

默认值在 `hardware/imu.h` 中，并作为可审查的校准起点：

- magnitude threshold：`1.6g`
- angular velocity threshold：`180 dps`
- detection window：`500ms`
- minimum peak interval：`80ms`
- cooldown：`1200ms`
- required peaks：`2`

这些仍需在真实 StickS3 上观察静止、轻拿、一次摇动和连续摇动数据后继续
校准。Shake 只在 Casting 和未完成的 LineResult 状态被采纳；完成六爻后
检测器被 reset，不会再生成额外爻。Button 始终可作为 fallback，且两种
输入都调用同一个 `DivinationSession::castLine()`。

## 电源管理安全边界（Issue #5）

PowerManager 的阈值和 inhibition 可在 host 上验证；真实 StickS3 才能确认
backlight、面板 sleep/wakeup、GPIO wake 电气条件和电流变化。当前 light sleep
只配置 Button wake，不依赖未经验证的 IMU motion interrupt。Light sleep 返回
后不执行 reset，session/history 由普通 RAM/NVS 保持，应用会强制重绘。

```text
Deep Sleep: DEFERRED
PENDING DEVICE VALIDATION
```

当前没有 StickS3 和电流计，因此不声明实际 mA、wake latency、续航、IMU
功耗下降或连续 sleep/wake 稳定性已通过。

## 真机安全边界

Phase 0 不自动联网，也不写入用户问题。第一次真机 Bring-up 请按 README 的
Next Step 先验证刷机、屏幕、按钮和原始 IMU 数据，再按
[`docs/power-management.md`](power-management.md) 的矩阵验证电源路径。

声音反馈只在普通 `m5stack-sticks3` environment 开启，默认使用 48/255 的
保守音量和短合成 tone；`m5stack-sticks3-mic-research` 明确关闭 Speaker，
避免与 ES8311 麦克风研究路径争用。声音播放不改变电源管理策略、不联网，也
不写入用户问题；完成电源路径验证后，再按
[`docs/audio-feedback.md`](audio-feedback.md) 的矩阵验证音量、听感和并发行为。

## Hardware v0.1 Bring-up validation

Tested hardware: M5Stack StickS3
MCU: ESP32-S3-PICO-1-N8R8
Date: 2026-08-30
PlatformIO environment: m5stack-sticks3
Firmware source: feat/hardware-v0.1-bringup (bring-up diagnostics enabled)
Firmware commit: 2ea2845

- USB upload: PASS (ESP32-S3-PICO-1, 8MB flash, 8MB PSRAM)
- USB serial: PASS (Windows dynamically assigned COM port; COM3 during this session)
- Display initialization: PASS; detected size 135x240 on the previous bring-up firmware; the typography branch keeps the same display path and loads the generated Noto Sans SC Medium VLW subset
- Display rotation/readability: the previous bring-up verified the panel path with `efontCN_10`; this branch adds the 240-glyph anti-aliased subset. Asset/build checks pass, while visual confirmation of the new font remains required per device session
- BtnA: PASS; BtnA -> PrimaryClick, M5.update() active
- BtnB: NOT VERIFIED; reopened `COM3 @ 115200` monitor 后再次短按未捕获 BtnB 事件。M5Stack 官方资料与 M5Unified `0.2.21` 实现均确认 `BtnA=KEY1/GPIO11`、`BtnB=KEY2/GPIO12`，当前代码映射一致；因此暂无代码 root cause，仍需确认实际物理按键/电气路径
- BMI270: PASS; accelerometer and gyroscope samples observed
- Button full flow: PASS; six lines produced in order, index 0 = 初爻, index 5 = 上爻
- Shake Detector: CODE VERIFIED; 默认启用，native tests 覆盖阈值、释放、峰间隔和 cooldown；仍需新固件真机回归

First captured button-mode result:

- Lines bottom-to-top: 少阳, 少阴, 老阳, 少阴, 少阴, 少阳
- Original hexagram: 山火贲 (22)
- Moving line: 三爻
- Transformed hexagram: 艮为山 (52)

此前旧版实验逻辑的一次交互曾观察到 8 次 `TRIGGERED`。本 Issue 已加入
释放门限、最小峰间隔、cooldown，以及完成态 reset；新固件仍应在真机上复测
正常拿起、明显摇动、单次摇动和连续六次摇动。

### Bring-up matrix

| 项目 | 状态 |
| --- | --- |
| USB / Flash | PASS |
| Display | PASS |
| BtnA | PASS |
| BtnB | NOT VERIFIED — monitor capture had no event; authoritative mapping matches code, physical input path remains the unresolved root cause |
| BMI270 | PASS |
| Button Mode | PASS |
| Shake Detector | CODE VERIFIED — native tests pass; hardware regression pending |
| Shake Full Flow | CODE VERIFIED — six Shake events complete six lines; hardware regression pending |
| Transient I2C log | NON-BLOCKING / MONITOR |

Known bring-up note: M5Unified emitted transient I2C `ack wait` diagnostics during startup; display and BMI270 subsequently initialized and operated successfully. This remains NON-BLOCKING / MONITOR; no random delay, I2C clock, or initialization-order change was made.

The authoritative button mapping used for this verification is M5Stack StickS3 documentation plus the pinned M5Unified `0.2.21` implementation: `BtnA` reads KEY1/GPIO11 and `BtnB` reads KEY2/GPIO12.

Windows assigns the USB serial COM port dynamically. The project does not require a fixed upload_port or monitor_port.

## Wi-Fi（Issue #7 新增）

`Esp32WifiManager` 是对 ESP32 Arduino `WiFi` 的适配器，实现
`application::WifiController` 接口：

- 默认 `Off`，只有用户从设置页显式触发才 `WiFi.begin()`。
- 连接由主循环 `update(nowMs)` 非阻塞推进，不 `delay` 等待；
  `kConnectionTimeoutMs = 15000` 超时后停止尝试，等待用户重试/关闭。
- `Connected` / `Timeout` 后不自动重连，满足保守策略。
- 凭据来自编译期宏 `JINGGUA_WIFI_SSID` / `JINGGUA_WIFI_PASSWORD`，
  由 `tools/wifi_credentials.py` 从环境变量注入；未配置时固件仍可
  编译/离线运行，设置页提示「未配置 Wi-Fi」。
- 日志使用 `[WiFi]` 前缀，不打印密码；UI 只显示 SSID。

## 安全 OTA（Issue #16）

当前 StickS3 `m5stack-sticks3` 使用 `default_8MB.csv` 与 `qio_opi` memory type。
已检查固定 Arduino ESP32-S3 SDK config：`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=1`；
`default_8MB.csv` 提供 `ota_0` / `ota_1` 两个 0x330000-byte app slot、独立 `otadata`
与 NVS。`tools/check_ota_support.py` 在 PlatformIO build 后核验这些配置和固件大小；
不能仅以应用编译宏替代 bootloader rollback 检查。

OTA client 只在 Connected 页用户长按并确认后启动。HTTPS 默认关闭 redirect follow，
最多跟随三次，并限制到 GitHub 同仓库 Release manifest 或 GitHub release-assets hosts；
manifest 版本/URL、镜像长度、SHA-256 和 ESP image 校验均通过后才设置 inactive slot。
新镜像完成 display 与 state-machine 初始化后确认 boot；pending image 若基础启动失败则
请求 ESP bootloader rollback。NVS 历史与当前 app slot 不参与写入。

构建环境的 `JINGGUA_OTA_ROOT_CA` 必须是 PEM trust anchor；缺少时 fail closed，
普通固件仍可编译和离线使用。v0.3.0 累积预览版注入 `JINGGUA_FIRMWARE_VERSION`，并
发布 `firmware.bin`、manifest 与 Windows USB 烧录包，详见 [`ota.md`](ota.md)。GitHub
Pre-release 不会被设备固定的 `releases/latest` 地址发现；当前没有可用 StickS3，真实
更新、中断/掉电和 rollback 均为 `PENDING_HARDWARE_VALIDATION`，不是软件门禁通过的替代项。

### Wi-Fi Provisioning TODO

本 Issue 只完成连接流程，未实现正式的凭据下发。未来候选方案（另行评估）：

- BLE / Serial 配网向导（设备进入 AP 模式 + App 下发 SSID/密码）
- 二维码配网（SmartConfig / WPA2-PSK 解析）
- WebServer 配网页
- 凭据持久化到 NVS

在实现 provisioning 之前，真机 Wi-Fi 验证使用构建期环境变量（见 README
「Wi-Fi 开发配置」），不会把真实 SSID/密码提交到仓库。
