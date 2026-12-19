# Payload/NodeJS — Node.js 运行环境目录（按系统版本多包）

> 【在这里填写具体内容】

不同 Windows 版本支持的 Node.js 版本不同，这里放 **多个官方 Windows 版 Node.js ZIP 发行包**：

| 文件 | 对应系统 | 建议版本 |
|---|---|---|
| `node12.zip` | Windows 7 / Windows 8 | node-v12.22.12-win-x64.zip |
| `node18.zip` | Windows 8.1 / Windows 10 / Windows 11 | node-v18.20.8-win-x64.zip |

- 下载地址：https://nodejs.org/dist/ （选择对应版本的 `node-vX.Y.Z-win-x64.zip`，与本项目架构一致）
- 直接把下载到的 zip **改名**为 `node12.zip` / `node18.zip` 放进本目录，**不要解压**。
- 系统版本 → 包的映射、各系统允许的 Node 版本区间在
  `config/runtime.json` → `node.osMap` 中配置（win7/win8 → node12，
  win8.1 → node18，win10/11 → node18，default → node18）。
- 安装时只解压当前系统对应的包到 `<安装目录>\runtime\node\`
  （去掉 `node-vX.Y.Z-win-x64\` 首层目录），是 Keep Going 专属私有运行环境，
  **不会覆盖或影响系统中其他软件使用的 Node.js**。
- 检测系统已有 Node.js 时，同样按当前系统允许的版本区间判断是否复用。
- 如果使用 32 位构建（--arch x86），请放 win-x86 的 zip。

示例：

```
Payload/NodeJS/
├── node12.zip     （官方 node-v12.22.12-win-x64.zip 改名）
└── node18.zip     （官方 node-v18.20.8-win-x64.zip 改名）
```
