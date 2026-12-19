# Payload/Resources/Logo — Logo 目录

> 【在这里填写具体内容】

放入 **Keep Going 的 Logo 图片**，建议 `logo.png`（透明背景 PNG 效果最好，也支持 JPG/BMP）。

- 配置位置：`config/installer.json` → `logo.file`（默认 `Resources/Logo/logo.png`）
- 安装器初始界面按 `logo.idleWidth/idleHeight/idleY` 居中显示，
  安装中缩小移动到顶部（`activeWidth/activeHeight/activeY`），安装完成再放大回中央。
- 构建脚本会用它自动生成 EXE 图标（`tools/make_ico.py`）。
- 如果不放 Logo，安装器会用橙色文字标题代替，EXE 用占位图标。

示例：

```
Payload/Resources/Logo/
└── logo.png    （建议 512x512 以内，透明背景）
```
