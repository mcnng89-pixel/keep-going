# Keep Going（Win8.1 / 10 / 11） · 100 MB 以内的老电脑 AI 助手
# Keep Going (Win8.1 / 10 / 11) · A sub-100 MB AI assistant for old computers

> 中文：让每一台电脑都能使用 AI。
> English: Bringing AI to Every Computer.

![Keep Going 界面](screenshot-main.jpg)

## 用之前先知道三件事 / Before you start
1. **要联网** —— 模型在 DeepSeek 云端，不是本地部署
   **Needs internet** — the model runs in the cloud, not locally.
2. **要自备 API Key**（[platform.deepseek.com](https://platform.deepseek.com) 申请）
   **Bring your own API key** — get one free at platform.deepseek.com.
3. **不需要显卡** —— 程序本体约 200 KB；安装包（含 Node + 资源）约 50 MB，整体在 100 MB 以内
   **No GPU needed** — the app is ~200 KB; the installer (with Node + assets) is around 50 MB, under 100 MB.

## 📥 下载 / Download

| 系统 / OS | 去哪儿下 / Where | 运行时 / Runtime |
|---|---|---|
| **Windows 8.1 / 10 / 11** | [Gitee](https://gitee.com/quiet-solitude/keep-going/releases) · [GitHub](https://github.com/mcnng89-pixel/keep-going/releases) | Node 18（已内置 / bundled） |
| **Windows 7** | [keepgoing-win7](https://gitee.com/quiet-solitude/keepgoing-win7/releases) | Node 12（已内置 / bundled） |
| **Windows 8** | [keepgoing-win8](https://gitee.com/quiet-solitude/keepgoing-win8/releases) | Node 12（已内置 / bundled） |

> ⚠️ Win7 / Win8 两版尚未真机验证 / Win7 & Win8 builds are not yet verified on real hardware.

## ✨ 功能 / Features

- 云端模型对话（DeepSeek 或任意 OpenAI 兼容接口） / Chat with DeepSeek or any OpenAI-compatible endpoint

- 命令执行前先给你看，点「执行」才真跑 / Every command is shown before it runs — you click "Run"

- 本地文件读写、目录浏览、联网搜索 / Local file read/write, directory listing, web search

- Markdown 渲染（表格 / 代码块 / 粗体） / Markdown rendering (tables, code blocks, bold)

- 字体与字号切换、壁纸、液态玻璃主题 / Font & size switching, wallpapers, liquid-glass theme

- 控制台「公告」：最新更新日志 / 已知 Bug / 计划功能 / Console "Announcement": changelog, known bugs, roadmap

- 可选的 WebDAV 云同步 / Optional WebDAV cloud sync

## ⚙️ 要求 / Requirements

| 项目 / Item | 说明 / Notes |
|---|---|
| 系统 / OS | Windows 8.1+（64 位）；Win7/8 用对应版本 / 64-bit; Win7/8 via separate builds |
| Node.js | 18+（Win8.1 最高 18；Win10/11 可用 20/22） / 18+ (Win8.1 max 18) |
| 浏览器 / Browser | 新版 Chromium / Firefox / Any recent Chromium or Firefox |
| 网络 / Network | 能访问 `api.deepseek.com` / Must reach api.deepseek.com |

## 🚀 快速开始 / Quick start

1. 装好 Node.js（或用安装器） / Install Node.js (or use the installer)
2. 解压到任意目录 / Unzip to any folder
3. 双击 `启动 Keep Going.bat` / Double-click `启动 Keep Going.bat`
4. 浏览器打开 `http://127.0.0.1:8081` / Open http://127.0.0.1:8081

## 🔧 首次配置 / First run

1. **API Key**：向导里粘贴 sk- 开头的 key / Paste your sk- key in the wizard
2. 可选网盘同步（坚果云 WebDAV） / Optional cloud sync (Jianguoyun WebDAV)
3. 可选：把提示词粘贴到手机 DSH Go / Optional prompt for the phone app

## 🧭 它是什么 / 不是什么 · What it is / is not

- ✅ 本地网页界面 + 本地命令执行器 / A local web UI + local command runner
- ✅ 可选 WebDAV 同步 / Optional WebDAV sync
- ❌ 不是 DSH / Claude Code 的替代品，没有插件生态 / Not a replacement for DSH / Claude Code
- ❌ 不会在后台偷偷执行命令 / Never runs commands silently

## 📁 目录结构 / Project layout

```
dsagent.js      主程序（单文件，零 npm 依赖） / main program (single file, no npm deps)
version.json    当前版本 + 下载地址 / current version + download URLs
dev-list.txt    更新日志 / Bug / 计划 / changelog, bugs, roadmap
plugins/        可选插件 / optional plugins
context.md      给助手的背景资料 / background doc for the assistant
installer/      独立安装器源码 / standalone installer source
```

## 🛠 开发 / Development

需要 Node.js 18+，单文件、无构建步骤，`node dsagent.js` 运行。
Requires Node.js 18+, single file, no build step — just `node dsagent.js`.

## 📄 许可 / License

MIT License — 见 [LICENSE](LICENSE) / see LICENSE.

## 🔗 链接 / Links

- Gitee: <https://gitee.com/quiet-solitude/keep-going>
- GitHub: <https://github.com/mcnng89-pixel/keep-going>
- QQ 群 / QQ group: 334065487

---

由 懿楠YiNan 制作 · Made by 懿楠YiNan
与 DeepSeek Harness（DSH）无隶属关系 · Not affiliated with DeepSeek Harness.
