# Payload/Resources/Video — 宣传视频目录

> 【在这里填写具体内容】

放入 **Keep Going 的宣传视频**，建议 `promo.mp4`（H.264 编码，兼容 Windows 7 及以上系统自带解码器）。

- 配置位置：`config/installer.json` → `video.file`（默认 `Resources/Video/promo.mp4`）
- 安装过程中间区域播放，**默认静音、循环播放**；安装完成自动停止。
- 视频区域大小/位置/缩放方式/是否自动播放/是否循环/是否静音/后端/备用内容
  全部在 `video` 配置节中控制，更换视频只需换文件，无需改代码。
- 视频不存在或播放失败时，安装器显示备用内容（`fallbackText`/`fallbackImage`），
  **安装流程完全不受影响**。
- Windows N 版（欧洲版）可能缺少媒体组件，也会自动走备用内容。

建议参数：H.264 + AAC，720p 以内，时长 15–60 秒，体积控制在 10–30MB。

示例：

```
Payload/Resources/Video/
└── promo.mp4
```
