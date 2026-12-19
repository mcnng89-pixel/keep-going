# 发布流程（给作者自己看）

1. 改代码、跑 `node --check dsagent.js`，确认页面脚本也过检查
2. 更新 `CHANGELOG` 和 `VERSION`（规则：加功能 +0.1，小改动 +0.01）
3. 打两个包：
   - `KeepGoing-vX.Y.zip`（dist 目录，绿色版）
   - `KeepGoing-Setup-vX.Y.zip`（installer 目录，含 Node）
4. 在 Gitee 建 Release，tag 写 `vX.Y`，两个包都作为附件上传
5. 更新仓库里的 `version.json`（version / url / setupUrl / notes）
6. 用户的更新检测会读到新的 `version.json`，自己提示升级

## 注意

- `version.json` 的 `url` 指向程序包，`setupUrl` 指向安装包
- 不要提交 `key.txt`、`sync.json`、`config.json`、`sessions/`
- 安装包里的 Node MSI 是 Node 18.20.8（Win8.1 最后支持的版本）