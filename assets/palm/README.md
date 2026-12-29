# 掌中问 · StickS3 画面资源

固件直接内嵌这里的资源。日常编译使用仓库根目录的 PlatformIO 工程，无需安装图像工具、连接网络取图或烧录单独的文件系统。

- `art-*.bin` 为静卦原作，`light-*.bin` 为风与光小样。两套画笺各 64 幅。文件名中的数字是本组第一幅的卦序。每组 16 幅，前 68 字节依次记录 17 个小端 uint32 偏移量，最后一个等于文件长度。相邻两个偏移量之间是一幅完整的 135 × 240 基线 JPEG。
- 画面中已排入卦符、卦名、卦序和题句。第 33 卦沿用固件的「天山遁」字形。运行时再按页面标注本卦、之卦或收藏状态。
- `sky.jpg` 为摇卦、掷筊和菜单共用的 135 × 240 背景。
- `sprites.bin` 依次存放钱背、钱正、筊凸、筊平。铜钱每面 52 × 52，筊杯每面 52 × 86。像素按行存放，格式为小端 RGB565，透明键为 `0xF81F`。M5Canvas 绘制这些像素时启用 `setSwapBytes(true)`。

从仓库根目录执行 `node tools/palm_art.cjs` 可校验资源的分组、尺寸、透明键和总体积。此检查只用 Node 内置库。

## 从预览稿重制

重新制图才需要「静卦 · 掌中问」预览版的原始 `dist/` 目录，包括 `hex.js`、`app.js`、`ritual.js`、`sky.webp`、`art/`、`light/`。脚本会运行预览版的绘图函数，请使用自己信任的源文件。

本次制图使用 Node 24、`@napi-rs/canvas@0.1.100`、`sharp@0.35.6` 与 Noto Serif CJK。可用 `PALM_SERIF` 指定本机的常规体 TTC 路径。制图时校验固件 64 卦的卦名和爻序，先四倍绘制，再缩至屏幕尺寸。字形和 JPEG 字节会随渲染库和字体版本变化。

```sh
node tools/palm_art.cjs --generate /path/to/trusted/preview/dist
node tools/palm_art.cjs
pio run -e m5stack-sticks3 -t clean
pio run -e m5stack-sticks3
```

替换资源后先清理构建缓存，确保汇编器重新读取 `.incbin` 引用。
