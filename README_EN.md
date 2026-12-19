# Keep Going · AI Assistant for Everyone

> Bringing AI to Every Computer.

A lightweight, single-file AI client for old Windows machines. The model runs in the cloud, so no GPU is required — and the interface keeps a modern liquid-glass look even on a 2011 laptop.

![Keep Going](screenshot-main.jpg)

## Why

Most AI coding assistants require Windows 10+. Keep Going only needs Node.js and a browser, so Windows 7 / 8 / 8.1 machines can use it too.

- No GPU, no local model, no 10 GB download
- Portable version under 1 MB
- Commands are shown before they run — you click "Run" to actually execute

## Features

- Chat with DeepSeek (or any OpenAI-compatible endpoint you configure)
- Optional WebDAV cloud sync (context / timeline / latest messages)
- Local file read & write, directory listing, web search
- Markdown rendering (tables, code blocks, bold)
- Font / font-size switching, wallpapers, liquid glass theme
- Built-in "Announcement" panel showing latest changes, known bugs and planned features
- Console with model / thinking level / permission controls

## Download

| Your system | Where | Runtime |
|---|---|---|
| Windows 8.1 / 10 / 11 | [Gitee Releases](https://gitee.com/quiet-solitude/keep-going/releases) · [GitHub Releases](https://github.com/mcnng89-pixel/keep-going/releases) | Node 18 (bundled in installer) |
| Windows 7 | [keepgoing-win7](https://gitee.com/quiet-solitude/keepgoing-win7/releases) | Node 12 (bundled) |
| Windows 8 | [keepgoing-win8](https://gitee.com/quiet-solitude/keepgoing-win8/releases) | Node 12 (bundled) |

> Win7 / Win8 builds are **not yet verified on real hardware** — use at your own risk.

## Requirements

| Item | Notes |
|---|---|
| OS | Windows 8.1+ (64-bit); Win7 / Win8 via the separate builds |
| Node.js | 18+ (Win8.1 max is 18; Win10/11 can use 20/22) |
| Browser | Any recent Chromium / Firefox |
| Network | Must reach `api.deepseek.com` |

## Quick start (portable)

1. Install Node.js (or use the bundled installer)
2. Unzip to any folder
3. Double-click `启动 Keep Going.bat` (or run `node dsagent.js`)
4. Open `http://127.0.0.1:8081`

## First run

The wizard asks for:

1. **API Key** — from [platform.deepseek.com](https://platform.deepseek.com)
2. Optional **cloud sync** — WebDAV (Jianguoyun) setup
3. Optional prompt to paste into DSH Go on your phone

## What it is / is not

- ✅ A local web UI + local command runner
- ✅ Optional WebDAV sync
- ❌ Not a replacement for DSH / Claude Code, no plugin ecosystem (yet)
- ❌ Never runs commands silently — every command asks for confirmation

## Project layout

```
dsagent.js      main program (single file, zero npm dependencies)
version.json    current version + download URLs
dev-list.txt    changelog / bug list / roadmap (read by the Announcement panel)
plugins/        optional user plugins
context.md      background doc for the assistant
```

## Development

Requires Node.js 18+. Single file, no build step. `node dsagent.js` to run.

## License

See `LICENSE`.

## Links

- Gitee: <https://gitee.com/quiet-solitude/keep-going>
- GitHub: <https://github.com/mcnng89-pixel/keep-going>
- QQ group: 334065487
