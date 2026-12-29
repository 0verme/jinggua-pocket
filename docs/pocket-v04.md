# 静卦 Pocket V0.4 · StickS3 试烧指南

适用 M5Stack StickS3，ESP32-S3、8 MB Flash、8 MB PSRAM、135 × 240 竖屏。真机验收跟踪在 [#50](https://github.com/0verme/jinggua-pocket/issues/50)。

![掌中版的静心、落爻、本卦、之卦、详情、二维码、风与光画笺和掷筊](../assets/readme/palm-v04.png)

上图用固件中的 M5GFX 绘图代码在主机离屏渲染，每个画面均为 135 × 240。例卦为 0740，雷水解之山泽损。实机的屏幕颜色、动画帧率和扫码距离仍待确认。

## 先烧录

先备份重要资料，解压四段 USB 包。Mac 上在解压目录执行 `bash flash.command --dry-run` 检查包，再用 USB-C 数据线连接 StickS3。按住电源键，绿灯闪烁后松开，运行 `bash flash.command`。核对串口和实物型号，输入 `FLASH` 确认。需要 Python 3.9 或以上，首次运行会联网在独立目录安装 esptool。详见[包内说明及 Windows 命令](../tools/usb_flash/README.md)。

写入会替换原有程序和引导信息，重置 OTA 启动选择。标准布局的 NVS 区间 `0x9000–0xDFFF` 不在四段写入范围内。不同旧分区布局不保证保留资料。请勿把单独的应用镜像写到地址零。若要恢复旧程序，重新进入下载模式，用 [v0.3.0 预览版](https://github.com/0verme/jinggua-pocket/releases/tag/v0.3.0) 对应的完整 USB 包按[旧版说明](quick-start.md)烧录，或从该 tag 构建后用 PlatformIO 上传。

## 拿起来试

| 所在画面 | 操作 |
| --- | --- |
| 静心 | 轻快地左右摇两三下，或小幅来回转腕。看到铜钱翻动后，停稳约 400 ms 落一爻。也可短按 A 投一爻，长按 A 约 1 秒自动补完 |
| 逐爻 | 自下而上，金色菱形标出动爻。动画结束再投下一爻。短按 B 切换掷筊，保留本轮进度 |
| 成卦画笺 | 有动爻时按住 A 查看之卦，松开恢复。短按 A 看详情，B 出示二维码，再按 B 返回 |
| 问筊 | 第一掷前长按 A 换规则。摇动或短按 A 掷一次，B 返回摇卦。结束后短按 A 只重开，再投需重新操作 |
| 任一静止画面 | 长按 B 开菜单。短按 B 下移，A 确认，长按 B 退回原画面。菜单中可切换模式、重开、浏览画册、查历史、换画风或静音 |
| 六十四卦画册 | A 下一幅，B 上一幅，长按 A 在原作与风与光之间切换。朱印标记曾摇到的本卦与之卦，浏览不会记为摇到 |
| 往日记录 | 从最新一条开始，A 换记录，B 看画笺，再按 B 扫码。画笺或二维码按 A 回列表 |
| 息屏 | 按一下 A 或 B 唤醒，再松开。唤醒动作不计作一次投掷 |

菜单里选「返回本轮」可离开画册或历史。想清空未完成的爻或筊，选「重新开始」，A 确认、B 取消。画风、声音、已遇卦和最近 64 次完整卦象保存在本地。未完成的轮次和掷筊只在本次开机期间保留。

**一筊为定**　平凸各一为圣筊，双凸为阴筊，双平为笑筊。前两次笑筊可澄清再掷，第三次仍笑筊则本轮结束。

**三圣筊**　须连续三次圣筊。出现笑筊或阴筊即结束。本轮开始后无法更改规则，切换画面也不会解除锁定。

**离线与隐私**　默认固件不发起联网，二维码只含 `https://jinggua.app/?code=NNNN`，保留前导零。手机打开链接才访问网站。任何得到四位码的人都能还原六爻，分享时请留意。

## 开发与复核

```sh
pio run -e m5stack-sticks3
python3 tools/check_ota_support.py
python3 tools/package_sticks3.py
cmake -S test/native -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --parallel
ctest --test-dir build/native --output-on-failure
python3 -m unittest discover -s test/python -p 'test_*.py'
python3 tools/check_font_asset.py
python3 tools/check_format.py
node tools/palm_art.cjs
python3 tools/palm_qr_verify.py
```

打包输出到 `build/`，附带 SHA-256。最后一项独立扫码测试使用 C++17 编译器和 libzbar。资源已随源码提交，正常编译无需预览站、Node、制图工具或外部音源。替换内嵌美术、标题字体或音频后先执行 `pio run -e m5stack-sticks3 -t clean`。

- 默认入口为 `src/palm/main.cpp`。手势只控制时机，结果取自硬件随机源。重画不会重复取随机数或写入历史。
- 继续使用原六爻算法、四位码 V1 和历史记录 V1。NVS 单独保存双画册的共用已遇位图和偏好。
- 旧版联网入口保留在 `m5stack-sticks3-connected`。麦克风实验使用 `m5stack-sticks3-mic-research`。默认构建不注入 Wi-Fi 或 API 凭据。
- 在一台 StickS3 上试烧后，使用者确认轻摇手感改善。复测时请分别尝试平移、转腕和先重后轻的连续摇动，检查是否停稳后只落一次。再试快速拿起、放下和走动，记录误触情况。详见[检测原理与验证范围](hardware.md#imu-摇动检测)。
- 其余真机验收包括长短按、钱筊正反面与声音落点、扫码及结果一致性、掉电后记录、30 秒变暗、60 秒息屏、5 分钟轻睡眠与唤醒。
