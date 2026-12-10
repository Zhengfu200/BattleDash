# BattleDash

适用于 Windows x64、Geometry Dash **2.2091** 和 Geode **6.1.0**。

[下载 BattleDash v0.31.4](https://github.com/Zhengfu200/BattleDash/releases/download/v0.31.4/battledash.multiplayer.geode)。v0.31.4 使用协议 37，同一房间的两端需要安装相同版本。

开发进度与验收记录见 [项目交接日志](docs/PROJECT-LOG.md)。
从代码修改到本地双开交接的步骤见 [开发工作流](docs/DEVELOPMENT-WORKFLOW.md)。

## 竞技场局域网对战

发行包的同机双开、双机联机和验收步骤见 [安装与联机说明](docs/LAN-SETUP.md)。

1. 两名玩家把 `battledash.multiplayer.geode` 放进各自游戏安装目录的 `geode/mods`，再启动游戏。
2. 房主点主菜单 **BattleDash → Host LAN**，游戏会启动随模组分发的中继。房主离开房间时，中继自动退出。
3. 客机打开 BattleDash，从自动发现的房间中点 **Join**，也可输入房主的局域网 IPv4 并点 **View IP** 查看房间。同机双开使用 `127.0.0.1`。默认端口为 UDP `32145`。若改用其他端口，两边在 Geode 的 BattleDash 设置里填写相同的 `Server UDP port`。
4. 双方进入准备页并点 **Ready** 后自动载入竞技场。等待时可以点 **Cancel Ready**。客机在准备页离开或掉线后，房主继续留在房间。载入完毕后自动倒计时 3 秒，房主在青色左侧、客机在橙色右侧。
5. 从地面起跳会让剑绕 Cube 转一圈，普通剑刃在旋转中碰到对方 Cube 会扣一格血，每圈最多命中一次。中继判定命中、扣血和复活。血量耗尽时，玩家会在自己一侧的出生点满血复活。场内 Cube 和顶部头像使用各自选好的原版图标、主副色和发光，角色脚下保留青色和橙色的阵营标记。

从地面起跳后，落地前松开并再次按跳跃，可从当前位置获得一次黄色 Orb 的弹力。只有第一跳挥剑。地图 Orb 优先触发，触发后仍可在落地前使用二段跳。

## Jetpack 变身

被对方 Cube 用剑累计击杀三次后，按 **X** 可在原地变身 20 秒。地形或技能造成的死亡保留剑杀进度。一次最多存一份变身机会，用完后可以重新累计。双方可同时变身，各自计时。

变身期间用平台模式的方向键和跳跃键飞行，用鼠标瞄准。单击右键发射一颗火球，按住右键每 0.2 秒连发一颗。火球击中对方 Cube 扣一颗心，撞上障碍物时产生碰撞特效。已经发射的火球在变身结束后继续飞行。

变身期间顶部显示一颗金心，火球是唯一的战斗操作。正常到期时原地变回 Cube，恢复变身前的血量。受到对方 Cube 的有效伤害会立即阵亡，对方得一分，随后以满血 Cube 重生。

## 回合中的技能与得分

从 v0.23.0 起，每局开打后每过 **20 秒**，青橙双方各自等概率抽到一种技能，可以抽到相同技能。比分下方显示下次刷新的倒计时，左侧青字和右侧橙字显示双方当前技能与剩余秒数。被击倒期间计时继续，复活后可以使用剩余时间。

| 技能 | 持续时间 | 效果 |
| --- | --- | --- |
| Dual Swords 双剑 | 10 秒 | 两把剑相隔 180° 一起旋转，每圈最多命中一次，一次扣两格血。 |
| Mini Cube | 10 秒 | 切换为原版 mini Cube，移动、跳跃、Orb／Pad 和地图碰撞均使用原生 mini 规则，剑击受击框为普通尺寸的 60%。到期恢复普通 Cube。 |
| Long Sword 长剑 | 10 秒 | 剑刃伸至普通长度的 2.5 倍，剑尖距角色中心从 57 增至 94.5 个游戏单位。 |
| Invincible Shield 无敌盾 | 5 秒 | 自动格挡任意次数的敌方剑击。地图伤害照常结算，同时开右键盾时优先使用技能盾。 |
| Quad Swords 四剑 | 5 秒 | 四把剑相隔 90°，每把剑在同一次挥剑中均可独立扣一格血。 |
| Auto Attack 自动攻击 | 10 秒 | 剑在地面和空中持续旋转。 |
| Super Speed 超级速度 | 15 秒 | 水平移动速度翻倍，角色循环变色并留下彩虹拖尾。期间隐藏剑，无法挥剑或施放主动技能，冲撞仍扣半颗心，护盾可以格挡。 |
| Invisible 隐形 | 10 秒 | 隐藏角色和位置标记，剑仍然可见。 |
| Heal 回血 | 即时 | 补满当前生命的四格血，满血时抽到无效。 |

双方头像旁各有四颗原版像素爱心，每颗代表一格血。失去的爱心从外侧裂成两半，回血和复活时补回。普通命中时，两个窗口都会看到受击 Cube 闪白和命中位置的火花。致命一击在击倒位置播放被击倒者在原版图标库选择的死亡特效，素材不可用时使用通用破碎。外观和死亡特效在进入对局时读取。自选死亡动画使用原版图集，按固定帧间隔播放。

一个中继同时提供一间两人竞技场房间。爱心下方显示双方到中继的往返延迟和连接状态。对局中确认一方离开或断线后，另一方会看到比赛结束提示，可返回房间列表。

比分固定在屏幕顶部中央。击杀对手得 1 分，对手被地图机关杀死也得 1 分。达到至少 10 分且领先的一方获胜，10–10 时继续打到一方领先。双方都选择 **Play Again** 后，会在原房间满血回到出生点，从 0 比 0 开始。

Cube 按鼠标右键可展开最多 0.45 秒的护盾，格挡一次原本会命中的剑击。开盾后冷却 2.5 秒，本方爱心旁显示进度。开盾时阵营色像素波从角色向外展开。格挡时受击一侧闪亮，并向外扩散一圈冲击波。无敌盾带有金色脉冲。

房主可在准备页的 **Change Map** 中选择 **BD Grand Arena**（默认）、**BD Arena 67** 或 **BD Arena 91**。双方从各自的模组资源加载同一张图。BD Arena 67 和 BD Arena 91 有青橙双方重生点，并保留地图中的原版 Orb、Pad 和其他机关。选图步骤见 [内置地图联机](docs/LAN-SETUP.md#内置地图联机)。

准备页在左右两侧显示相向持剑的房主和客机。用 **Sword Skin** 的左右箭头循环切换 **Default**、**Diamond**、**Ember**、**Moonsteel**、**Solar** 和 **Void**。两端同步显示各自装备的剑，游戏会记住上一次确认的选择。

### 主动技能

开局后按 **E** 释放准备页装备的技能，每次施放最多命中一次。火球、激光、追踪尖刺和冰冻火球可以穿过地形，炸弹撞上地形后引爆。两端都能看到攻击特效，各自只看到自己的技能图标和 5 秒冷却。地图的 1 格为 30 游戏单位。

| 技能 | 效果 |
| --- | --- |
| Fireball 火球 | 八向各一枚，飞行 5 格，命中扣 1 颗心。 |
| Laser 激光 | 从施放位置向上下左右生成四道固定光束，最长保留 3 秒。对手触碰任意一道扣 1 颗心，命中或被格挡后四道同时消失。 |
| Homing Spike 追踪尖刺 | 以每秒 210 个游戏单位追踪对手，最长 3 秒，命中扣 2 颗心。 |
| Freeze Fireball 冰冻火球 | 四向各一枚，射程 60 格，可覆盖任一内置竞技场。命中后原地冻结 3 秒，伤害为 0。 |
| Bomb 炸弹 | 朝对手一侧抛出，撞上地图地形后爆炸。爆炸半径 48 个游戏单位，范围内的对手扣 1 颗心，护盾可格挡。 |

冻结期间无法操作。随机无敌盾优先格挡，右键盾可挡一次，格挡同时阻止伤害与冻结。死亡后冷却继续，重赛保留装备并重置冷却。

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

## 仓库文件导览

| 路径 | 用途 |
| --- | --- |
| [`src/`](src) | Geode C++ 客户端。包含竞技场和准备页、位姿与对局协议、房间浏览、地图载入，以及 HUD、角色和特效渲染。 |
| [`server/`](server) | Node.js UDP 中继和回归测试。`relay.mjs` 启动服务，`arena-room.mjs` 管理房间、协议和回合，`arena-combat.mjs` 统一判定血量、命中、格挡和复活。 |
| [`maps/`](maps) | 三张内置竞技场的地图数据。含可导入编辑器的 `.gdlvl`、供模组读取的 `.transfer.json`，部分地图附带布局预览和验证记录。 |
| [`resources/ui/`](resources/ui) | 随模组打包的剑皮肤和界面素材。 |
| [`tools/`](tools) | 地图转换、导出校验和相关自动化测试。 |
| [`mod.json`](mod.json)、[`CMakeLists.txt`](CMakeLists.txt)、[`cmake/RelayResources.cmake`](cmake/RelayResources.cmake) | 定义模组版本、Geode 与游戏兼容性、Windows 构建，以及打包地图、贴图和固定版本中继运行时的规则。 |
| [`start-lan.cmd`](start-lan.cmd)、[`.github/workflows/ci.yml`](.github/workflows/ci.yml) | 分别用于手动启动 LAN 中继和在 GitHub Actions 上运行回归。 |
| [`docs/`](docs)、[`AGENTS.md`](AGENTS.md) | 安装与验收步骤、开发工作流、版本交接记录和项目协作约定。 |

C++ 客户端按功能组织。修改对局生命周期或输入钩子时查看 [`Arena.cpp`](src/Arena.cpp)。房间列表、准备页和结算界面分别在 [`ArenaRoomUi.cpp`](src/ArenaRoomUi.cpp)、[`ArenaLobby.cpp`](src/ArenaLobby.cpp) 和 [`ArenaResultPopup.cpp`](src/ArenaResultPopup.cpp)。关卡装配在 [`ArenaLevel.cpp`](src/ArenaLevel.cpp)，对局 HUD 和特效由 [`ArenaHud.cpp`](src/ArenaHud.cpp) 及各 `Arena*Effects.cpp` 实现。[`MatchClient.cpp`](src/MatchClient.cpp) 管理客户端状态和远端插值，[`MatchClientSync.cpp`](src/MatchClientSync.cpp) 实现报文格式、收发和校验。

`resources/relay/`、`build/` 和 `.tools/` 由本地构建或测试环境生成，分别保存中继打包资源、构建产物和隔离实例。
