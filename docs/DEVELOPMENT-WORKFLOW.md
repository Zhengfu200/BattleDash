# BattleDash 开发工作流

## 1. 确认任务并实现

先读 [项目交接日志](PROJECT-LOG.md)，核对工作区状态、上次交付的版本和本次待验证的行为。保留其他开发中的改动。涉及联机协议时同时检查客户端与中继的包格式、版本判断和旧版本兼容。涉及地图、贴图或中继资源时检查 `mod.json` 和打包路径。

## 2. 运行自动化测试

在仓库根目录用 Node.js 运行房间、中继和地图工具回归，并检查 Git 差异。Node.js 版本参照 [`RelayResources.cmake`](../cmake/RelayResources.cmake) 中的 `relay_node_version`。改动涉及新的行为或回归风险时，补充对应覆盖。

```powershell
node --test 'server/*.test.mjs' 'tools/*.test.mjs'
git diff --check
```

测试或差异检查失败时，修复并重新运行，全部通过后再构建交付。GitHub 的 [BattleDash CI](../.github/workflows/ci.yml) 在推送和 Pull Request 时运行同一套 Node.js 回归。Arena 91 的常规回归读取仓库内的地图。修改该地图的生成逻辑时，在本地将 `BATTLEDASH_ARENA_91_SOURCE` 设为原始 `arena 91.gdlvl` 的路径，复跑同一命令以验证从原图重新生成的结果。

## 3. 构建并部署到本机隔离实例

1. 按 [README 的 Windows 构建说明](../README.md#编译-windows-模组) 配置 Geode SDK、bindings、Geode CLI 和 x64 C++ 工具链。在 x64 Developer PowerShell 中构建 Windows Release。已有配置时，运行 `cmake --build build/windows-2.2091`。
2. 检查 `build/windows-2.2091/battledash.multiplayer.geode` 内的 `mod.json`、Windows DLL 和清单资源，包括本次变更的地图、贴图或中继脚本。记录版本与 SHA-256。
3. 复用本机已配置的隔离 Host 和 Guest 目录，确认这两套实例均已退出。将同一份 `.geode` 复制到两套实例各自的 `geode/mods/`。用 `Get-FileHash -Algorithm SHA256` 核对构建包及两份安装包。当前隔离实例位于 `.tools/game-v6192-death-Host/` 和 `.tools/game-v6192-death-Guest/`，分别使用 `BattleDashFixHost.exe` 和 `BattleDashFixGuest.exe`，从各自目录启动。

## 4. 依次启动并交接窗口

先启动房主，等窗口可响应且本次 Geode 启动日志显示已加载 BattleDash，再启动客机并做同样的加载检查。某端启动失败时，查看该端日志并处理启动问题。双开成功后保持两个窗口打开，标明哪个是房主、哪个是客机，并说明本次待验收的行为。

**Codex 的游戏操作到启动为止。** 启动日志仅用于确认本次模组加载。双开后，建房、加入、选图、准备、开局和功能验证全部由开发者操作。Codex 不通过鼠标、键盘或桌面自动化代做任何实机验收。开发者可按 [同机双开与游戏内验收步骤](LAN-SETUP.md#同一台电脑双开) 在两个窗口操作。同机联机地址为 `127.0.0.1`。

## 5. 记录验证结果

在 [项目交接日志](PROJECT-LOG.md) 写明日期、改动、关键决策、相关文件、自动化测试和构建结果、包哈希及双端启动情况。游戏内操作和功能验证标记为「待开发者验收」，收到开发者确认后再记录已通过的项目。若开发者发现问题，修复后重新执行测试、打包、部署和双开交接。
