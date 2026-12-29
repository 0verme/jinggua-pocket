# 静卦 Pocket · StickS3 试烧

仅适用于 **M5Stack StickS3（ESP32-S3、8 MB Flash）**。请先备份设备上的重要数据。烧录会替换现有程序，试烧版仍需真机验证。脚本会核对芯片和容量，但不能区分所有使用同款芯片的开发板。请自行确认实物型号。

## 在 Mac 上烧录

1. 完整解压 ZIP 到一个可写的本地文件夹。打开终端，输入 `cd `（包含空格），把解压后的文件夹拖进终端，按回车。
2. 先运行 `bash flash.command --dry-run`。这一步只检查文件、芯片标记和分区布局，无需联网或连接设备。
3. 关闭串口监视器，用 USB-C **数据线**连接 StickS3。建议先断开其他开发板。按住电源键，看到绿色指示灯闪烁后松开，进入下载模式。
4. 运行 `bash flash.command`。首次运行会在当前文件夹内创建 `.venv`，联网安装 `esptool>=4.8,<5`，不会替换系统 Python。需要 Python 3.9 或更新版本和 venv。
5. 核对终端中的端口和设备型号。输入大写 `FLASH` 并回车才会连接设备，检查芯片和容量，通过后写入。直接回车会取消。写入中请勿拔线或断电。
6. 终端报告完成后查看设备画面。未自动启动时，轻按一次电源键复位。

有多个 USB 串口时脚本会列出候选并停止。可拔下、重新接入设备比对端口，确认后用实际名称替换示例。

```bash
bash flash.command --port /dev/cu.usbmodem101
```

## 在 Windows 上烧录

安装带 Python 启动器的 Python 3.9 或更新版本，在解压目录打开 PowerShell。先执行第一行检查。进入下载模式后执行第二行。把 COM5 改为设备管理器中显示的串口，只有一个 USB 串口时可省略 `--port COM5`。确认与写入步骤同上。

```powershell
py -3 -I flash.py --dry-run
py -3 -I flash.py --port COM5
```

## 写入范围与数据

| 地址 | 文件 | 用途 |
| --- | --- | --- |
| 0x0000 | bootloader.bin | ESP32-S3 引导程序 |
| 0x8000 | partitions.bin | 8 MB 分区表 |
| 0xE000 | boot_app0.bin | 初始化 OTA 选择，启动 app0 |
| 0x10000 | firmware.bin | 主应用，最大 0x330000 字节 |

四个文件分段写入，不做整片擦除。按本项目标准分区布局，NVS 位于 0x9000 至 0xDFFF，烧录时不覆盖。其他分区布局下旧资料可能无法读取。保留 NVS 也意味着旧设置仍可能留在设备上。请勿把 `firmware.bin` 单独写到 0x0000。

## 排查

- **无串口或连接超时**　检查线材、下载模式和端口。下载模式可能导致端口名变化。退出其他占用串口的程序。传输不稳定可在烧录命令末尾追加 `--baud 115200`。
- **依赖安装失败**　检查电脑网络及 Python 环境。如移动过整个文件夹，可重新解压到新目录重试。全程无需管理员权限。
- **文件校验失败或芯片不符**　停止烧录，核对来源和设备。不要强行跳过检查。包内 `SHA256SUMS` 可检查文件损坏，核对来源请使用发布者单独提供的 ZIP 校验值。
- **中途断电**　再次进入下载模式，重新执行完整烧录，勿单独补写一个文件。

参考 [M5Stack StickS3 下载模式](https://docs.m5stack.com/en/core/StickS3) 和 [Espressif esptool 4.x 烧录说明](https://docs.espressif.com/projects/esptool/en/release-v4/esp32s3/esptool/basic-commands.html)。

## 第一次体验

开机在「静心」页摇动两三下再停稳，或按 A 投一爻。长按 A 约一秒自动补完。成卦后短按 A 看详情，有动爻时按住 A 看之卦，B 显示二维码。尚在起卦时按 B 切到掷筊，第一掷前长按 A 换规则。静止时长按 B 打开菜单，B 下移、A 确认，可进入画册、历史、切换模式或重开。

如需退回旧版，请使用 [v0.3.0 完整 USB 包](https://github.com/0verme/jinggua-pocket/releases/tag/v0.3.0) 和对应版本说明重新烧录。
