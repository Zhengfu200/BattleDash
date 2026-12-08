# BattleDash

适用于 Windows x64、Geometry Dash **2.2091** 和 Geode **6.1.0**。

[下载 BattleDash v0.25.1](https://github.com/Zhengfu200/BattleDash/releases/download/v0.25.1/battledash.multiplayer.geode)

开发进度与验收记录见 [项目交接日志](docs/PROJECT-LOG.md)。

## 竞技场局域网对战

发行包的同机双开、双机联机和验收步骤见 [安装与联机说明](docs/LAN-SETUP.md)。

1. 两名玩家把 `battledash.multiplayer.geode` 放进各自游戏安装目录的 `geode/mods`，再启动游戏。
2. 房主点主菜单 **BattleDash → Host LAN**，游戏会启动随模组分发的中继。房主离开房间时，中继自动退出。
3. 客机打开 BattleDash，从自动发现的房间中点 **Join**，也可输入房主的局域网 IPv4 并点 **View IP** 查看房间。同机双开使用 `127.0.0.1`。默认端口为 UDP `32145`。若改用其他端口，两边在 Geode 的 BattleDash 设置里填写相同的 `Server UDP port`。
4. 双方进入准备页并点 **Ready** 后自动载入竞技场。等待时可以点 **Cancel Ready**。客机在准备页离开或掉线后，房主继续留在房间。载入完毕后自动倒计时 3 秒，房主在青色左侧、客机在橙色右侧。
5. 从地面起跳会让剑绕 Cube 转一圈，普通剑刃在旋转中碰到对方 Cube 会扣一格血，每圈最多命中一次。中继判定命中、扣血和复活。血量耗尽时，玩家会在自己一侧的出生点满血复活。场内 Cube 和顶部头像使用各自选好的原版图标、主副色和发光，角色脚下保留青色和橙色的阵营标记。

从地面起跳后，落地前松开并再次按跳跃，可从当前位置获得一次黄色 Orb 的弹力。只有第一跳挥剑。地图 Orb 优先触发，触发后仍可在落地前使用二段跳。

从 v0.23.0 起，每局开打后每过 **20 秒**，青橙双方各自等概率抽到一种技能，可以抽到相同技能。比分下方显示下次刷新的倒计时，左侧青字和右侧橙字显示双方当前技能与剩余秒数。被击倒期间计时继续，复活后可以使用剩余时间。

| 技能 | 持续时间 | 效果 |
| --- | --- | --- |
| Dual Swords 双剑 | 10 秒 | 两把剑相隔 180° 一起旋转，每圈最多命中一次，一次扣两格血。 |
| Mini Cube | 10 秒 | 切换为原版 mini Cube，移动、跳跃、Orb／Pad 和地图碰撞均使用原生 mini 规则，剑击受击框为普通尺寸的 60%。到期恢复普通 Cube。 |
| Long Sword 长剑 | 10 秒 | 剑刃长度加倍，剑尖距角色中心从 57 增至 82 个游戏单位。 |
| Invincible Shield 无敌盾 | 5 秒 | 自动格挡任意次数的敌方剑击。地图伤害照常结算，同时开右键盾时优先使用技能盾。 |
| Quad Swords 四剑 | 5 秒 | 四把剑相隔 90°，每把剑在同一次挥剑中均可独立扣一格血。 |
| Auto Attack 自动攻击 | 10 秒 | 剑在地面和空中持续旋转。 |
| Super Speed 超级速度 | 15 秒 | 水平移动速度翻倍。 |
| Heal 回血 | 即时 | 补满当前生命的四格血，满血时抽到无效。 |

双方头像旁各有四颗原版像素爱心，每颗代表一格血。失去的爱心从外侧裂成两半，回血和复活时补回。普通命中时，两个窗口都会看到受击 Cube 闪白和命中位置的火花。致命一击在击倒位置播放被击倒者在原版图标库选择的死亡特效，素材不可用时使用通用破碎。外观和死亡特效在进入对局时读取。自选死亡动画使用原版图集，按固定帧间隔播放。

一个中继同时提供一间两人竞技场房间。爱心下方显示双方到中继的往返延迟和连接状态。对局中确认一方离开或断线后，另一方会看到比赛结束提示，可返回房间列表。

比分固定在屏幕顶部中央。击杀对手得 1 分，对手被地图机关杀死也得 1 分。达到至少 10 分且领先的一方获胜，10–10 时继续打到一方领先。双方都选择 **Play Again** 后，会在原房间满血回到出生点，从 0 比 0 开始。

按鼠标右键可展开最多 0.45 秒的护盾，格挡一次原本会命中的剑击。开盾后冷却 2.5 秒，本方爱心旁显示进度。开盾时阵营色像素波从角色向外展开。格挡时受击一侧闪亮，并向外扩散一圈冲击波。无敌盾带有金色脉冲。

内置竞技场的中央地面有尖刺，两侧有黄色跳跃 Orb 和通向对侧高台的传送门。联机时碰到尖刺会扣一格血，双方都会看到受击特效。传送门进入即触发，出口用对应颜色标记。

房主可在准备页的 **Change Map** 中选择 **BattleDash Arena**、**BD Grand Arena** 或 **BD Arena 67**。双方从各自的模组资源加载同一张图。BD Arena 67 有青橙双方重生点，保留原地图的 Orb、Pad 和重力 Portal。选图步骤见 [内置地图联机](docs/LAN-SETUP.md#内置地图联机)。

## 现有联机原型

在内置关卡和已发布的在线关卡，同一服务器、房间码和关卡版本里的玩家可以互相看到半透明方块。位置和旋转会平滑更新，死亡或失去连接的方块会消失。

1. 房主安装 Node.js 20 或更新版本，在项目目录运行 `node server/relay.mjs --host 0.0.0.0`。默认端口为 `32145/UDP`。同一台电脑的本地测试可直接运行 `node server/relay.mjs`，只监听 `127.0.0.1`。
2. 每名玩家把 `battledash.multiplayer.geode` 放到 Geometry Dash 安装目录的 `geode/mods`，再启动游戏。
3. 在 Geode 模组菜单打开 BattleDash 设置。`Server IPv4 address` 填房主的局域网或 VPN IPv4 地址，房主自己可以填 `127.0.0.1`。所有人填相同的端口和区分大小写的 `Room code`，再进入同一关卡。关卡中修改设置后，退出并重新进入关卡。
4. 左上角会显示房间中的其他玩家数量。网络或防火墙需要允许朋友访问房主的 UDP 端口。

每个房间最多 32 人。中继用于受信任的局域网或私人 VPN。房间码用于分组，原型未实现账号认证或流量加密。玩家各自开始、重试和通关，其他玩家的方块只用于显示。原型同步各玩家的主角色位置、旋转、存活可见状态和重试次数。

## 编译 Windows 模组

使用 Visual Studio 2026 的 C++ 桌面开发工具、CMake 3.25 或更新版本、Ninja 和 Geode CLI 4。在 x64 Developer PowerShell 中执行以下命令。解压 [Geode SDK v6.1.0](https://github.com/geode-sdk/geode/releases/tag/v6.1.0) 的源码，并把同一发布页 Windows ZIP 里的 `Geode.lib` 放入 SDK 的 `bin/6.1.0/`。将 [Geode bindings `72d9992e`](https://github.com/geode-sdk/bindings/tree/72d9992ed8ddc89e1bde8f784aa508647dd17060) 解压或检出到本地。

```powershell
$env:GEODE_SDK = 'C:\path\to\geode-6.1.0'
$env:GEODE_BINDINGS_REPO_PATH = 'C:\path\to\bindings-72d9992e'
cmake -S . -B build/windows-2.2091 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/windows-2.2091
```

构建后的 `.geode` 包位于 `build/windows-2.2091/`。首次配置会获取并校验 Windows x64 的 Node.js 运行时和许可证。中继只使用 Node.js 内置模块。
