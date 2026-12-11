# BattleDash 项目交接日志

## 当前交接（2026-12-10）

**当前 GitHub 发布版本为 v0.31.4，联机协议 37。** 目标环境为 Windows x64、Geometry Dash 2.2091、Geode 6.1.0。隔离房主和客机已确认加载本次构建。Jetpack 朝向修复待开发者实机复验。 [GitHub Release](https://github.com/Zhengfu200/BattleDash/releases/tag/v0.31.4)

| 任务 | 当前行为 |
| --- | --- |
| 地图与房间 | 选图移除了首张 BattleDash Arena。默认选中 BD Grand Arena，另可选择 BD Arena 67 和 BD Arena 91。两端加载随包地图，双方准备并载入后倒计时 3 秒。 |
| 对战与血量 | 中继统一判定命中、格挡、扣血和复活。满血 4 颗心，HUD 支持半颗心。击杀得 1 分，至少 10 分且领先的一方获胜。 |
| 剑皮肤 | Diamond、Ember、Moonsteel、Solar 和 Void 均有准备页粒子及对局残影。Diamond 的晶屑与剑弧已调蓝。Long Sword 的剑尖距角色中心 94.5 个游戏单位，渲染和命中判定使用相同长度。 |
| 主动技能 | 准备页可装备 Fireball、Laser、Homing Spike、Freeze Fireball 或 Bomb，对局按 E 施放，冷却 5 秒。四种原有主动技能已有独立粒子。冰球四向射程 60 格，追踪尖刺速度减半至每秒 210 个游戏单位。 |
| Bomb | 按 E 朝对手一侧抛掷，撞上已映射地形时引爆。爆炸半径 48 个游戏单位，范围内的对手扣 1 颗心，护盾可格挡。双端同步火光、冲击环和飞散粒子。 |
| Super Speed | 持续 15 秒，水平移动速度翻倍。角色循环变色并产生彩虹拖尾，剑隐藏，挥剑及主动施放禁用。冲撞每次扣半颗心，贴住只结算一次，分开后可再次命中。 |
| Invisible 与位置指示 | 隐形持续 10 秒，角色隐藏，剑仍可见并可攻击。对手离开视野时，屏幕边缘以方块图标指示方向。隐形期间隐藏位置指示。 |
| Jetpack | 累计三次对方 Cube 剑杀后按 X 变身 20 秒。鼠标瞄准，按住右键每 0.2 秒发射一颗火球。双端同步载具、乘坐的 Cube 和朝向。 |

### 实现与验证

- 对局规则在 `server/arena-combat.mjs`，房间与协议在 `server/arena-room.mjs` 和 `src/MatchClientSync.cpp`，竞技场对局由 `src/Arena.cpp` 协调，HUD 与特效分别在 `src/ArenaHud.cpp` 和各 `src/Arena*Effects.cpp`。炸弹判定的地形盒由 `server/bomb-terrain.mjs` 从三张随包地图解析，覆盖已映射的方块、平台和尖刺。
- v0.31.4 的 Node.js 回归通过 95 项，跳过 1 项需原始 Arena 91 文件的可选复核。Windows Release 构建成功并核对 DLL 和 14 份资源。构建包和两端安装包的 SHA-256 均为 `96699099AB659DEB1968D5D89EAE2143453D5101D10CF93278E8CEFB44799AE6`。
- 安装包位于 `build/windows-2.2091/battledash.multiplayer.geode`。房主与客机启动日志分别为 `Geode 2026-12-10 17.42.33.log` 和 `Geode 2026-12-10 17.42.34.log`，均确认加载 v0.31.4。游戏内实机结果以开发者确认为准。
- 后续按 [开发工作流](DEVELOPMENT-WORKFLOW.md) 测试、构建、部署并依次启动隔离房主和客机。构建临时文件与下载缓存在 D 盘，外网请求沿用系统代理。同机联机使用 `127.0.0.1`。完整对局、双机 LAN 和延迟指标待验收。

<details>
<summary>历史交接快照（2026-12-05，v0.15.0）</summary>

## 当前进度（2026-12-05）

BattleDash `v0.15.0` 面向 Windows x64、Geometry Dash `2.2091` 和 Geode `6.1.0`。用户已确认上一版双端格挡通过验收。新版默认竞技场已加入尖刺、传送门、侧高台和跳跃 Orb，并已在游戏内确认地图可加载。

| 模块 | 已实现的行为 |
| --- | --- |
| 房间和准备页 | `Host LAN` 启动随 `.geode` 打包的 Node.js 中继。客机可从局域网列表加入，也可用 `View IP` 手动查看。双方都准备才加载，均加载完后倒计时 3 秒。可取消准备，客机离开准备页后保留房间。默认 UDP 端口为 `32145`。 |
| 竞技场和战斗 | 专用 Platformer 关卡，青色房主在左、橙色客机在右。跳跃触发一圈挥剑，每圈最多一次有效接触。满血四格，被击倒后在自己一侧的出生点满血复活。 |
| 地图元素 | v11 有一处中央地刺、双侧黄色跳跃 Orb、通往对侧高台的两道传送门。联机尖刺每次扣一格，连续接触只扣一次，重新接触至少间隔 0.85 秒。 |
| 占点和回合 | 中央高台连续独占满 5 秒得 1 分。争点或空点时清空未结算进度。Cube 在范围内跳跃仍算占点。先到 10 分获胜，双方都点 `Play Again` 后在原房间开始新一局。 |
| 外观和受击 | 场内 Cube、HUD 头像用玩家所选原版图标及配色，脚下保留阵营标记。普通命中双端显示白闪和火花。致命一击用被击倒方选择的原版死亡特效，素材不可用时用通用破碎。 |
| 网络状态和断线 | 两端 HUD 显示双方各自到中继的往返延迟与连接状态。对局中确认离开或断线后结束比赛，`Back to Rooms` 弹窗恢复光标，也可按 `Esc` 返回。 |
| 格挡 | 鼠标右键触发最长 450 毫秒的阵营色护盾，展盾即开始 2.5 秒冷却。护盾消耗于一次原本就会命中的剑击，擦到外环时继续有效。开盾与挥剑可同时进行。双方看到开盾与格挡火花，冷却进度仅自己可见。复活延续原冷却，新回合重置。 |

## 关键实现和依据

- 中继统一决定命中、扣血、格挡、复活、占点及回合阶段。`server/arena-combat.mjs` 在两次位姿快照之间对剑刃进行采样，先判定剑是否实际接触 Cube，再比较接触时间与护盾生效区间。因此盾环外缘擦碰不会消耗护盾，迟到的开盾请求也无法格挡先发生的接触。
- `server/arena-room.mjs` 在双方回复中使用同一个命中事件 ID，由双方分别确认。`src/MatchClient.cpp` 接收战斗事件与护盾状态，`src/Arena.cpp` 绘制场内盾环及本地冷却，`src/ArenaHitEffects.cpp` 绘制格挡时的白金波纹与火花。`server/arena-control-point.mjs` 保存独占计时。
- `src/EmbeddedRelay.cpp` 从模组资源启动中继，等待就绪信号后建房，并处理端口占用与中继退出。`cmake/RelayResources.cmake` 按 SHA-256 校验固定版本的 Windows x64 Node.js 和许可证，再从 `server/` 同步运行脚本。协议字段变更时应一起检查 `src/MatchClient.cpp` 和 `server/arena-room.mjs`。

- `src/Arena.cpp` 保留原占点及出生坐标，新增镜像路线。黄色 Orb 用原版关卡对象的重复激活属性。传送门借用原版图集，进门后的位移由客户端执行，按现有位姿同步流程显示。超过 150 世界单位的位移视为不连续快照，`server/arena-combat.mjs` 从抵达时刻开始检查剑击，避免扫过传送路径。尖刺由 `server/arena-room.mjs` 仅在 v11 启用，复用既有受击事件、死亡和复活流程，护盾不消耗。

## 验证记录

| 日期（北京时间） | 检查 | 结果 |
| --- | --- | --- |
| 2026-12-04 | Windows Release 构建与 Geode 打包 | `build/windows-2.2091/battledash.multiplayer.geode` 已生成。包内声明 `v0.14.1`、GD `2.2091`、Geode `6.1.0`。包内四个中继脚本与 `server/` 一致。 |
| 2026-12-04 | 中继自动化测试 | 运行 `node --test server/arena-room.test.mjs server/relay-managed.test.mjs`，24 项全部通过，包括护盾只消耗一次、擦边保持、到期边界、复活冷却、双端事件与端口生命周期。 |
| 2026-12-04 | 同机历史对局 | 房主与客机 Geode 日志均显示 21:25:29 从左右席位开局，21:27:22 记录 `10 - 0`，21:27:49 再次开局。客机日志另有退出结算记录。 |
| 2026-12-05 | 双开启动 | 00:00 两个测试实例均出现可响应的游戏窗口，房主与客机日志均记录加载 `v0.14.1`。两个测试目录中安装的模组包与构建产物 SHA-256 一致。 |
| 2026-12-05 | 双端格挡 | 用户确认双端格挡已验收。 |
| 2026-12-05 | v0.15.0 中继回归 | 27 项全部通过，新增覆盖尖刺双端事件、再接触与冷却、护盾不消耗、死亡复活、越过尖刺和传送不扫过中途。 |
| 2026-12-05 | v0.15.0 构建与地图加载 | Windows Release 打包成功，包内中继脚本与 `server/` 一致。测试实例日志确认进入 Arena v11，练习画面可见尖刺、传送门、落点标记和黄色 Orb。桌面操作随后由用户按 Esc 停止。 |

`v0.15.0` 本地模组包 SHA-256 为 `7FE5F503E42B25FFBCD9491986F0ED02612CD81721FEAE4BEF13AEDE501F25A9`。

`v0.14.1` 模组包 SHA-256 为 `641C77E427F79C00EA077EB74DD9E27FFAF5C66025BE4B557BB77BF95C172038`。

## 源码与安装包

`main` 用于保存源码、测试、构建配置和文档。可直接安装的 `.geode` 放在对应版本的 GitHub Release 附件中。`resources/relay/` 由 CMake 生成，`build/` 和 `.tools/` 保存本机构建及双开测试文件。

## 下次验收

按 [安装与联机说明](LAN-SETUP.md) 用两端 v0.15.0 实机验证尖刺扣血与受击画面、传送落点与远端显示、Orb 反复激活，并走一遍占点路线。双机 LAN 表现仍待确认。

后续更新时追加日期、变更、关键决策依据、复现方法与验证结果。区分已实现、已通过自动化测试和已通过实机验收。

</details>

## 2026-12-05｜社区 Platformer 地图初筛

- 仅做选图调研，未导入关卡或改动游戏代码。按双人跳斩、两侧复活、中央独占 5 秒的规则筛选，而非按单人通关难度排序。
- 候选：[Grand Arena Showdown（104957364）](https://gdbrowser.com/104957364) 优先参考竞技场构图，不移植原作生存波次；[Globed Hide n Seek（102231709）](https://gdbrowser.com/102231709) 是为多人制作的追逐空间，适合考察能否裁出两条进点路线；[Flipswap Factory（98439428）](https://gdbrowser.com/98439428) 参考像素工厂的平台辨识度，首版不做翻板同步。
- 验证与待验收：核对了公开关卡页的名称、署名及 ID，另查阅竞技场和工厂关卡的通关展示说明。未在 BattleDash 双端试玩，也未确认改编授权。原型应交换出生边测回点时间，并确认两条路线都能在守方占满 5 秒前打断计时。

## 2026-12-05｜自定义地图功能立项

- 在 [BattleDash 自定义地图与选图](https://chatgpt.com/space/page_b9c316a7a1ac8191b1c98580799dce33) 记录目标。玩家能选地图，也能用原版 Platformer 引擎运行添加了双方出生点和占点区域的社区关卡。
- 已确认首版从游戏本地编辑器中已有的可编辑 Platformer 副本导入。玩家可以使用已复制到编辑器的社区关卡，由原版游戏处理在线下载和复制。
- 已确认在 Geometry Dash 原版关卡编辑器里标注两个出生点和占点范围，利用现有的地图视图、缩放与网格对齐。已查阅本地 2.2091 对象绑定。标记的具体保存方式以及编辑坐标与实机坐标是否一致，待原型验证。
- 已确认客机进房后从房主自动接收地图，版本校验通过后才能准备。当前 `server/relay.mjs` 仅监听 UDP，现有对局包适合高频位姿更新。可靠传图的通道待定，后续需要验证同机和双机收图、传输中断与校验失败。
- 已确认房主能在准备页换图，切换后双方重新准备，客机须先同步新地图。再来一局沿用本局地图，保留现有连战流程。后续要验证换图期间旧地图的传输结果和准备状态不会生效。
- 已确认首版兼容固定地形、尖刺、跳跃球、跳板和固定传送门。移动平台和开关门需要同步碰撞状态，留待后续。只读核对发现 v11 的黄色跳跃球沿用原版对象，固定尖刺和传送目前由 BattleDash 自己处理。自定义图仍需实测原版机关，并验证尖刺扣血和短距离传送不造成剑刃路径误伤。
- 已确认多屏自定义地图沿用原版跟随镜头。当前 `src/Arena.cpp` 为内置图固定镜头位置和尺寸，后续应验证双方在不同画面时仍看到同一比分，以及复活、传送和重新进入占点区域时镜头及计分正常。
- 已确认原版终点在 BattleDash 对战中失效，其余不兼容机关阻止导入，并报出对象类型和位置。该处理保留占点胜负和关卡路线。待验证触发原版终点不会结束比赛或改变原关卡进度，以及不兼容对象的提示足以让作者定位和修正。
- 已确认用编辑器里的 BattleDash 标记按钮放置两个出生点和占点对角。方案页补充从制图到开局的流程。待验证重新打开关卡后标记仍在、导入位置与实机一致，以及中继和两端共用同一版地图。
- 已确认分三阶段验收：制图导入先核对本地坐标和标记，联机换图再验证自动传图与准备状态，最后在完整对局回归机关、镜头、计分、重赛和内置竞技场。优先在传图原型验证同号 TCP 与现有 UDP 共存，实际方案由双端连通性与错误处理验证决定。
- 用户已审阅并认可整份方案，方案页状态已设为完成。相关基线见 `src/Arena.cpp`、`server/arena-room.mjs` 和 `server/arena-control-point.mjs`。本次为规划，未改游戏或进行实机验收。实施从制图导入开始。

## 2026-12-05｜自定义地图第一阶段

- `src/ArenaMaps.cpp` 和 `src/ArenaMaps.hpp` 加入原版编辑器标记、本地副本导入及左右出生点预览。标记由原版文字对象持久保存，绑定地图中的两个出生点和占点对角。预览以临时副本运行，隐藏标注文字、停用原版终点，沿用原版跟随镜头。
- 本机独立测试存档验证过青色标记保存后仍被识别、缺少橙色标记时报错，以及 `QA Crossscreen` 可从两边出生。Geode 日志记录世界坐标青色 (165, 225)、橙色 (1245, 225)。27 项中继测试通过，v0.16.0 完成打包。原版编辑器进度条曾被按钮覆盖，已移动按钮。
- 重复标记、零面积占点、不兼容机关提示和占点框的最后一轮实机验收因桌面操作停止而待复核。

## 2026-12-05｜自定义地图第二阶段

- v0.17.0 将房主选图接入准备页。客机自动下载，校验 SHA-256 后才能准备。换图增加房间当前地图版本和准备世代，清空双方准备，重赛继续使用已加载的地图。`src/Arena.cpp`、`src/ArenaMaps.cpp`、`src/MatchClient.cpp` 负责选图、校验与进入原版关卡。
- 局域网传图使用 `src/MapTransfer.cpp` 和 `server/map-transfer.mjs`，走与 UDP 同号的 TCP。中继要求对应房间、准备世代和有效席位，只有本机房主能改图。地图数据设有大小和超时边界。对战地图的出生与占点坐标由中继和客户端共同使用，内置图的地图元素保持原逻辑。
- 已验证 Windows Release 及发行包，包内五个中继脚本与源码一致。29 项 Node.js 测试通过，覆盖 TCP 端口冲突、接收失败后的席位更换、同名异版、过期确认和双方准备。两个 Windows C++ 测试客户端已验证实际地图传输、SHA-256、换图清除准备并进入加载阶段。
- 模组包 SHA-256 为 `AAE36A4317604EB93B342CFD57F0162A0AB276AA7F859D406E9AE2C831CA88D0`。发行包在 `build/release/BattleDash-v0.17.0-windows-x64.zip`。
- 待验收：两个原版游戏窗口的准备界面与自定义地图加载、两台真实设备的 LAN 收图。自定义地图固定机关、受击、传送与完整计分仍需第三阶段验证。

## 2026-12-05｜社区地图改编规划

- 新建[社区关卡 BattleDash 竞技场方案](BATTLEDASH-COMMUNITY-ARENA-PLAN.md)，沿用 v0.17 的自定义地图流程。用户确认从获准改编的 Grand Arena Showdown（`104957364`）可编辑副本截取，保留中央竞技场和左右侧台。方案已补充出生点、占点框、交付与验收步骤，待用户审阅。
- 已回读方案文档，并核对 `docs/LAN-SETUP.md`、`src/ArenaMaps.cpp` 与 `server/arena-control-point.mjs`。现有流程支持普通大小单人 Cube Platformer 和四个编辑器标记。实机由用户验收，待确认双方重生位置、进点路线与占点计分。
- 按用户要求把现有方案扩成开发交接文档，补充裁切与机关处理、四个标记的坐标口径、交付物、离线检查和分项实机验收。待用户提供单关卡可编辑副本并发出实施指令。

## 2026-12-05｜Grand Arena 社区竞技场离线交付

- 用户要求读取交接日志与社区竞技场方案并实施，随后提供 `D:\Project\BattleDash\Grand Arena Showdown.gdlvl`。在独立输出目录制作地图，未修改原文件、游戏存档或现有模组源码，未启动或操作游戏。源文件 SHA-256 为 `93a3ee316d6106ae8ee54775ff04b6631c37c4a1707d16c4193036a7db094831`。
- 新增 `tools/community-arena.mjs`，固定输入版本、双层解码、按场地区域与对象层/组筛选，再清理旧波次与移动依赖。输出 [maps/grand-arena/BD-Grand-Arena-v1.gdlvl](../maps/grand-arena/BD-Grand-Arena-v1.gdlvl)、原版展开数据、中继 JSON、碰撞布局示意及 `validation.json`。完整导入、坐标和验收说明见 [maps/grand-arena/README.md](../maps/grand-arena/README.md)。
- 源场地区域为编辑器 `x=1200..2610, y=330..1065`，统一平移 `(-1170,-240)`；右侧台与对应装饰再下降 60，消除原场地左右高差。保留三层中央台、两侧侧台、边界、4 个黄色跳球及 1,856 个源视觉对象，删除 21,512 个原对象。最终 2,161 个对象，普通 Cube Platformer；两侧台宽 120、中央高台宽 150，镜像常规路线每级升高 45、几何间隙不超过 30，另补回程/外侧半层台及顶部边界。上述几何约束不等于已完成跳跃或 5 秒回点实测。
- 关键安全修正：原装饰层包含 24 个真实 `#216` 尖刺，属性 `96` 只是 No Glow。将其连同同位置的 48 个 `#2041/#3042` 尖刺外观移除；其余视觉对象显式设 `121=1`（No Touch），保留/新增的 `#1/#83` 专门承担碰撞。原侧台由脚本运动改成固定；平台保留单向通过属性，黄色跳球设重复激活。移除原自定义歌曲/SFX 依赖，沿用内置音轨 21；不标记地图为已验证通关。
- 四标记编辑器坐标依次为出生 `(270,225)`、`(1200,225)`，占点对角 `(660,390)`、`(810,480)`；导入器加一次 Y+90 后为出生 `(270,315)`、`(1200,315)`，占点 `(660,480)..(810,570)`。普通中层站立中心在框外，框内中心跳跃/擦边仍按现有规则计时，超过框顶则重置。
- 验证：`node --check tools/community-arena.mjs` 通过；`node tools/community-arena.mjs` 的 12 组检查通过，包含编码往返、头与标记、原关系清理、尖刺与 No Touch、支撑/镜像/封闭边界/路线几何、跳球重复、实际中继载荷字节与 SHA-256/准备门禁、实际占点逻辑。独立只读布局复核未发现静态几何阻断问题。`node --test server/arena-room.test.mjs server/relay-managed.test.mjs` 在允许本机回环端口的环境重跑，29/29 通过；此前受限沙箱中的两个网络超时不作为通过证据。
- 待用户验收：My Levels 原生文件导入与 BattleDash 对象工厂校验，Left/Right 出生、装饰和碰撞是否吻合、Cube/单向台/黄球手感、双方交换阵营测 5 秒回点、金框短跳及下层通行、真实双机收图、复活、占点、完整回合与重赛。本次不把离线布局图或中继测试记为实机通过。交付哈希详见 `maps/grand-arena/validation.json`。
- 格式终审：只读核对本地 GD 2.2091 原生入口 `My Levels → Import Levels`，接受 `*.gdlvl` 单关卡容器；BattleDash 本身再从 Local Copies 导入。`k13` 是可编辑，保留 true；`k14` 才是验证状态，显式设 false。原生导入可能把显示作者改为当前玩家，因此来源署名同时写入关卡描述和场内文字。未以此静态核对代替实际导入。

## 2026-12-06｜双开交给用户验收

- 按用户要求启动房主 `.tools/game-v610-host/BattleDashMapQA.exe` 与客机 `.tools/game-v610-guest/BattleDashSmoke.exe`。沿用不同 EXE 名称以隔离 `%LocalAppData%/BattleDashMapQA` 和 `%LocalAppData%/BattleDashSmoke` 测试存档，未覆盖日常游戏存档或重新安装模组。
- Computer Use 返回两个独立 Geometry Dash 窗口；截图确认客机已进入主菜单，房主当前停在 `BattleDash Maps → Local Copies`，列表显示 `Grand Arena Showdown`。本次未点击导入、建房、加入或开局，不据此认定交付的 `BD-Grand-Arena-v1.gdlvl` 已导入。
- 启动证据：`.tools/game-v610-host/geode/logs/Geode 2026-12-06 02.18.47.log` 第 94 行与 `.tools/game-v610-guest/geode/logs/Geode 2026-12-06 02.19.06.log` 第 92 行均记录加载 `battledash.multiplayer v0.17.0`，GD `2.2091`、Geode `6.1.0`。两端模组包 SHA-256 均为 `AAE36A4317604EB93B342CFD57F0162A0AB276AA7F859D406E9AE2C831CA88D0`。日志存在外网 DNS 探测超时，未见 BattleDash 加载错误。
- 待验收：新地图实际导入、左右预览、双端建房收图及完整对局仍由用户操作确认；本次仅确认双开和模组加载成功。

## 2026-12-06｜原图导入提示诊断

- 用户在导入 `Grand Arena Showdown` 时截图提示 `Start as a normal-size Cube with default gravity and one player.`。只读核对 `src/ArenaMaps.cpp:148-154`，该提示来自关卡头的初始形态检查，并非文件读取失败。
- 用 `tools/community-arena.mjs` 的 `decodeLevel` 只读解码两个现有文件并复现相同条件：根目录原图 `kA2=5`（Robot），因此被拒绝，且没有 BattleDash 四标记；交付图 `maps/grand-arena/BD-Grand-Arena-v1.gdlvl` 名称为 `BD Grand Arena`，`kA2=0`，其他受检开关均为 0、Platformer 为 1，具备四标记，不触发此次初始形态拒绝。
- 应先通过原版 `Create → My Levels → Import Levels` 导入交付文件，再在 `Maps → Local Copies` 选择 `BD Grand Arena`，不是同名原作。仅把原作改成 Cube 不等于完成竞技场适配。
- 本次仅诊断并记录，未修改游戏、关卡或存档。交付图的游戏内完整导入与试玩仍待用户验收。

## 2026-12-06｜原版文件导入失败：Base64 填充缺失

- 用户反馈原版导入弹窗 `No levels were imported.`。只读检查发现生成器 `tools/community-arena.mjs` 的 `pack` 使用 Node `toString('base64url')`，省略了填充；交付文件长度 12,758，模 4 为 2，末尾缺少 `==`。先前 Node 自身的编码往返测试容忍此情况，不能证明原版兼容。
- 静态核对本机 GD 2.2091 `LocalLevelManager::importLevelsFromFile`（RVA `0x46ecf0`）调用 `ZipUtils::decompressString`；`libcocos2d.dll` 的解码实现只在遇到 `=` 时输出最后不足四字符组的尾字节。
- 在独立诊断进程调用现有游戏 DLL 的 `base64Decode`，未连接或改动游戏进程：交付文件外层应解出 9,568 字节，实际只解出 9,567 字节，gzip 流不完整；仅在内存补 `==` 后解出完整 9,568 字节，gzip 完成，XML 长度 14,285。原图及交付文件内层编码均解码完整，问题定位于交付文件外层填充。
- 本次仅诊断、未修改交付文件或游戏存档。待授权修正生成器以保留 Base64URL 填充、重新生成成品并补充原版兼容回归，再验证真实导入。完整实机导入尚未通过。

## 2026-12-06｜击杀计分与地图转换规划

- 新建 [BattleDash 击杀计分与地图转换](https://chatgpt.com/space/page_3d03346b4adc8191aa11b9eaf19aa884)，记录移除占点、以击杀计分、双方比分固定在屏幕顶部居中，以及编辑器仅需双方重生点即可转换关卡。
- 用户确认先到 10 分获胜，地图机关致死也给对手 1 分，旧地图转换时自动忽略 `Zone Corner`。`src/ArenaMaps.cpp` 的地图库存放原始关卡数据，可在读取时兼容旧标记。已回读规划页确认保存。
- 只读核对 `server/arena-combat.mjs` 和 `server/arena-room.mjs` 后，用户确认中继同次结算达到 10–10 时继续比赛，直到一方领先。中继统一按回合与生命计分，自定义图的原版机关死亡拟经游戏回调上报。
- 用户已接受整份方案并要求开始实施，规划页已标记完成。

## 2026-12-06｜v0.18.0 击杀计分与双开验收

- `server/arena-room.mjs`、`server/arena-combat.mjs` 将计分移到中继死亡结算。同一生命周期最多加 1 分，内置尖刺和自定义地图机关致死都给对手计分。中继先结算同次更新的死亡，再判定达到至少 10 分且领先的一方获胜。重赛归零。移除占点模块，保留中央平台及地图路线。
- `src/Arena.cpp` 统一内置图和自定义图的顶部居中比分。`src/MatchClient.cpp` 与 `src/MatchClient.hpp` 通过现有对局包上报自定义图本机角色的原版死亡，按回合、席位及当前生命去重，复用中继复活。对局协议版本提升至 13，模组版本提升至 v0.18.0。
- `src/ArenaMaps.cpp`、`src/ArenaMaps.hpp` 只需不同位置的青色和橙色重生点。旧 `Zone Corner` 文本在生成对战副本时自动过滤，地图传输只需两点坐标。更新 `tools/community-arena.mjs` 及其测试，重新生成 `maps/grand-arena/` 两点版成品与示意图，原始关卡文件保持原哈希。
- 验证通过：`node --test server/arena-room.test.mjs server/relay-managed.test.mjs tools/community-arena.test.mjs` 共 34 项，覆盖同时双杀、重复上报、重赛、两点地图传输和编码填充。Grand Arena 生成器的 12 项检查全部通过。Windows Release 构建和 Geode 打包成功，包内四个中继脚本与源码逐字节一致。发行包 `build/release/BattleDash-v0.18.0-windows-x64.zip`，内含 `.geode` SHA-256 `232430F0108B3B9A6A4D28CBE175B7678E33073598086CFEE97FC9275E105CEB`。
- 双开使用隔离存档的 `BattleDashKillHost.exe` 与 `BattleDashKillGuest.exe`。首次同时启动后在 Cocos2d 主循环出现崩溃。用户按 Esc 停止自动操作，随后按其要求分先后重开。日志 03:09:21 与 03:09:37 确认两端加载 v0.18.0，均出现可响应的 Geometry Dash 窗口。实际建房、顶部比分、新旧地图原生导入、机关致死复活及完整对局由用户继续验收。

## 2026-12-06｜Arena 67 实机问题诊断

- 双端 Geode 日志确认房主和客机同步并加载了 `arena 67` revision 1。03:27:54 开局，03:28:00 以 10–9 结算；第二局 03:28:08 开局，03:28:15 以 9–10 结算。自定义图未启用内置竞技场的中继尖刺，连续速死与 `server/arena-combat.mjs` 的 650 ms 复活及 `src/Arena.cpp` 的原版死亡上报路径相符。
- 只读解码隔离房主存档。BattleDash 地图库 `arena-maps-v1` 中的 `arena 67` 有 91 条记录，其中 2 条是重生标记，联机版共 89 个对象（79 个 `#1`、8 个 `#1743`、2 个 `#918`），没有黄色 Orb `#36`。原版 `CCLocalLevels.dat` 中同名编辑器关卡有 114 条记录，包括 2 个 `#36`，且同一对重生点的 X 坐标均比联机快照多 690。`src/ArenaMaps.cpp` 从导入时保存的快照选图，受支持的 Orb 会随对象记录保留；本次双方同步的是无 Orb 的另一个副本。
- 联机快照中的重生标记在编辑器 `(142,30)` / `(825,30)`，转换为世界 `(142,120)` / `(825,120)`。在两点正下方均找不到关卡自带的承托地块。现行转换只校验重生点存在且位置不同，联机死亡后返回同一点，导致出生落空的重生位置会反复触发死亡和计分。现有日志未记录原版死亡回调的位置和对象，具体触发条件仍待带诊断日志的实机复现。
- 本次核对双端日志、库与编辑器存档的解码对象清单，以及 `src/ArenaMaps.cpp`、`src/Arena.cpp`、`server/arena-combat.mjs`、`server/arena-room.mjs` 的载入与结算路径；本次未修改关卡、存档或游戏源码。待验收包含 Orb 的副本，以及有承托地形的两个重生点。

## 2026-12-06｜v0.19.0 竞技场仅使用模组内置地图

- 按用户要求移除 BattleDash 编辑器标记、主菜单 Maps、本地导入及预览。`src/Arena.cpp` 的准备页保留房主选图，固定提供原内置 **BattleDash Arena** 和随包发布的 **BD Grand Arena**。两端从各自的模组资源载入同一张图。旧地图库和原版关卡存档保持原样。
- `src/MatchClient.cpp`、`src/ArenaMaps.cpp`、`server/arena-room.mjs` 将选图改为中继校验固定编号。仅房主可在准备页换图，换图清空双方准备状态，重赛保留地图。协议提升至 v14，移除 TCP 传图客户端、服务和打包项。用已有 Grand Arena 成品作为内置资源，省去从原版编辑器导入的步骤。
- 验证：中继和地图生成器测试共 34 项通过。两个实际 Windows C++ `MatchClient` 通过本机 UDP 验证选中 Grand Arena、清空旧准备状态、地图就绪后同时进入加载。Windows Release 构建通过，核对 Geode 包内 Grand Arena 数据和三个中继脚本与源码逐字节一致。发行包 `build/release/BattleDash-v0.19.0-windows-x64.zip`，内含 `.geode` SHA-256 `c6806194858d7c767656eb9101a90b54254af4ea8a97f2af26f07dd8f670ebc9`。
- 实机待验收：确认原版编辑器没有 BattleDash 按钮，双端依次开局两张内置图，检查 Grand Arena 的双方出生点、4 个黄色 Orb 以及重赛地图。

## 2026-12-06｜v0.19.1 移除离线练习入口

- 按用户要求从 LAN Rooms 菜单移除 **Practice Left** 和 **Practice Right**，将 **Host LAN** 居中。`src/Arena.cpp` 清理练习回调、离线挥剑状态和无会话场景入口。房间发现、建房流程和 v14 对局协议沿用现有实现，使用说明同步更新。
- Windows Release 构建和 Geode 打包通过。扫描包内 DLL，确认练习标签已移除、`Host LAN` 仍存在。中继和地图生成器 34 项测试通过。发行包 `build/release/BattleDash-v0.19.1-windows-x64.zip`，内含 `.geode` SHA-256 `4205d96f231b9446e33edd061cc3092dec41c6d3e8594dc5735c3bdc7437ed11`。
- 实机待验收：打开 LAN Rooms，检查底部 **Host LAN** 居中，并通过此前的入口建房或加入。

## 2026-12-06｜v0.19.1 双开实机复核

- 用隔离档案启动 `BattleDashMenuHost.exe` 和 `BattleDashMenuGuest.exe`。两端 Geode 日志确认加载 v0.19.1，并在 10:22:12 同步载入 **BD Grand Arena**，10:22:16 从左右席位开局。房主日志为 `.tools/game-v6191-menu-Host/geode/logs/Geode 2026-12-06 10.21.38.log`，客机日志为 `.tools/game-v6191-menu-Guest/geode/logs/Geode 2026-12-06 10.21.44.log`。
- Grand Arena 双端选图、载入、倒计时和重赛进入下一局已实机确认。画面显示顶部比分、黄色 Orb 和连续复活，实战未通过。两局分别在开局约 7 秒和 6 秒后以 9–10 结束。该问题也在内置 Grand Arena 复现，先前对 Arena 67 的出生点推测不足以解释本次故障。
- 用户按 Esc 停止自动操作，两窗口保留并可响应。本次仅验证并记录，没有改代码。菜单移除与居中的实际画面、经典 **BattleDash Arena** 对局、Grand Arena 连续死亡的具体触发条件仍待验收。

## 2026-12-06｜v0.19.2 修复开局连续死亡

- 核对 Geometry Dash 2.2091 的 `PlayLayer::destroyPlayer` 与 Geode 绑定布局，确认原版 `m_anticheatSpike` 碰撞探测也进入死亡回调。原版按对象唯一 ID 识别该探测并提前返回，v0.19.1 的对战钩子提前拦截下来并上报中继，可能导致每次重生后反复计同类死亡。`src/Arena.cpp` 将探测交回原版处理，实际死亡仍由中继结算，并记录真实死亡的对象和位置供复核。
- 双方必须用 v0.19.2。竞技场版本升为 15，防止旧客户端误报死亡影响新客户端的房间。自动测试覆盖旧版加入被拒、实际地图死亡去重和计分，34 项通过。Windows Release 构建、Geode 资源及发行包核对通过。`.geode` SHA-256 为 `705eebb1941cdb6eab50957c5cd6f48a2923bc5747f7bb92184a091dfd5bd520`，安装包在 `build/release/BattleDash-v0.19.2-windows-x64.zip`。
- 实机：隔离双开 `BattleDashFixHost.exe` 和 `BattleDashFixGuest.exe`，两端日志确认加载 v0.19.2。房主画面确认 LAN Rooms 底部 Host LAN 居中，练习按钮已移除。首次双开出现既往同一 Cocos2d 启动崩溃，分别重启后加载成功。用户操作后经典图在 10:34:59 同步开局，Grand Arena 在 10:35:28 同步开局。10:36:11 回读两端日志仍无原版死亡上报或回合结算，已超过旧版 6–7 秒即结算的复现区间。证据见 `.tools/game-v6192-death-Host/geode/logs/Geode 2026-12-06 10.31.06.log` 和 `.tools/game-v6192-death-Guest/geode/logs/Geode 2026-12-06 10.32.11.log`。用户按 Esc 停止自动操作，实际机关致死后复活仍待单独复验。

## 2026-12-06｜黄色 Orb 二段跳规划

- 新建 [BattleDash 黄色 Orb 二段跳](https://chatgpt.com/space/page_329ef5d90e3c8191a89fecf634e4573f)。记录首次起跳位置生成黄色 Orb，第二次按跳跃触发二段跳并消耗 Orb。触发距离、时限、与挥剑及原版 Orb 的关系和双端可见范围待确认。
- 已核对简报保存。本轮仅规划，后续拟核对 `src/Arena.cpp`、`src/MatchClient.cpp` 与 `server/arena-combat.mjs` 的输入与联机依赖，实机验收待实施后执行。
- 用户确认第二次按键可在远离 Orb 时从当前位置向上弹起，起跳点的 Orb 随即消失。已回读简报确认保存，下一项待确认有效时间。
- 用户确认二段跳在本次落地前都可使用，下落时也有效，落地时未使用的 Orb 自动消失。已回读简报。只读核对 `src/Arena.cpp` 的离地检测与 `server/arena-combat.mjs` 的挥剑序号，第二段弹跳是否额外挥剑待确认。
- 用户确认只在第一次起跳触发挥剑，二段跳仅提供弹跳。已回读简报确认保存。只读核对 Geode 2.2091 的 `PlayerObject::ringJump` 与原版按键状态，同一次按键可用两个 Orb 时的顺序待确认。
- 用户确认地图 Orb 优先，成功触发后保留起跳点的 Orb，待下一次独立按键使用。已回读简报确认保存。对手可见范围仍待确认。
- 用户确认临时 Orb 双方可见，只有生成者能用。已补充并回读实施方案和验收，涵盖首跳与第二次按键的识别、原版地图 Orb 优先，以及按回合和生命同步生成、消耗及移除。用户已接受整份方案，规划页标记为完成。待开始实施并验证物理手感和双端画面。

## 2026-12-06｜v0.20.1 直接二段跳

- 根据实际演示反馈，移除 v0.20.0 起跳时生成的临时黄色 Orb、阵营外圈及消耗闪光。`src/Arena.cpp` 在地面起跳后记录本次腾空的二段跳资格。松开再按后，方块从当前位置调用与上一版相同的黄色 Orb 弹跳参数。只有第一跳增加挥剑序号。成功触发地图 Orb 的按键优先交给地图，玩家可以在落地前择机再跳。落地、死亡、复活和新回合会清理资格。
- `src/MatchClient.cpp`、`src/MatchClient.hpp`、`server/arena-room.mjs` 和 `server/arena-combat.mjs` 使用已有的角色位置同步显示第二段轨迹，移除了临时 Orb 状态和坐标传输。对局版本为 17，上一版 280 字节的客户端请求会收到版本不匹配提示。使用说明与验收步骤见 `README.md` 和 `docs/LAN-SETUP.md`。
- `server/arena-room.test.mjs`、`server/relay-managed.test.mjs`、`tools/community-arena.test.mjs` 共 35 项通过。用生产代码中的按键与起跳方法编译了隔离的 C++ 测试，覆盖长按、走下平台、下落时以黄色 Orb 的速度参数补跳、地图 Orb 优先、第三次按键、挥剑计数、落地与重置。Windows Release 构建成功，逐项比对包内 DLL、三个中继脚本和 Grand Arena 地图，并复核发行 ZIP 中的模组。`build/release/BattleDash-v0.20.1-windows-x64.zip` 中 `.geode` 的 SHA-256 为 `547b62e115fe0d5d3d91e569af23d13b2111019905b04c4746a28de51c34fdba`。
- 实机待验收：双方安装 v0.20.1 后观察两端起跳点和二段跳轨迹，比较下落途中补跳与原版黄色 Orb 的实际手感。此前双开记录对应 v0.20.0。

## 2026-12-06｜v0.20.1 双开验收准备

- 将 `build/windows-2.2091/battledash.multiplayer.geode` 部署到 Host 和 Guest 隔离安装，核对两端 SHA-256 与发行包一致。房主窗口响应后启动客机。
- 房主日志 `Geode 2026-12-06 11.27.59.log` 和客机日志 `Geode 2026-12-06 11.28.01.log` 均记录加载 `battledash.multiplayer v0.20.1`。桌面会话复核时，两端窗口均有响应，进程号分别为 23948 和 25288。
- 待用户进房验收双端起跳点无临时 Orb、下落补跳的黄色 Orb 弹力及首跳挥剑。

## 2026-12-06｜GitHub v0.20.1 发布准备

- 目标为 `Zhengfu200/BattleDash` 的 `main` 分支和 `v0.20.1` 标签。按用户要求选择 `build/windows-2.2091/battledash.multiplayer.geode` 作为唯一上传的 Release 附件，可直接放入 `geode/mods`。
- 重新运行房间、托管中继和地图工具的 35 项测试，全部通过。复核安装包为 35,834,215 字节，SHA-256 与上次双开安装包一致。发布后需从 GitHub 下载复核。
- 发布完成：`v0.20.1` 标签对应 `3c63b19`，已在 GitHub 标记为 Latest。通过公开下载链接取回唯一上传的 `battledash.multiplayer.geode`，大小为 35,834,215 字节，SHA-256 为 `547b62e115fe0d5d3d91e569af23d13b2111019905b04c4746a28de51c34fdba`，与本地双开版本及 GitHub 记录一致。

## 2026-12-06｜第二张社区竞技场候选：The Vermin Queen

- 推荐 [The Vermin Queen（113710225，YoReid）](https://gdbrowser.com/113710225) 的 **Colosseum**，只截取横向斗兽场，不移植整个 Platformer。查看[作者实录 2:00 的章节入口](https://www.youtube.com/watch?v=bM0v6sJHByM&t=120s)，约 2:06 可看到完整场地：连续的中央石地板、左右台阶状带刺边缘及拱廊背景。关卡页核对了名称、作者、ID 与 Platformer 类型。
- 适配方向：与 BD Grand Arena 的多层平台区分，做成以地面交锋为主的紧凑地图。保留石地板和静态美术，给左右等距的出生点留出安全承托；首版去掉 Boss、攻击、流程触发和原版 Orb 特殊逻辑，清掉出生附近的尖刺。可在两侧补对称低台供跳斩绕行，中央不设占点，沿用当前击杀计分。
- 本轮只更新日志，未导入、裁切或改动关卡、游戏源码与存档。待确认改编及随包发布授权、取得可编辑副本、核对裁切边界和触发器依赖；原型须双端交换出生边，检查复活安全、回到交战区的距离和边缘致死计分。

## 2026-12-06｜The Vermin Queen 素材与授权核对

- 只读查询 `https://gdbrowser.com/api/level/113710225`，确认 `The Vermin Queen`、`YoReid`、`Plat`；普通和带 `download` 参数的响应均未提供可验证的复制状态。未找到明确覆盖改编和随 BattleDash 随包分发的作者公开授权。关卡可在线游玩或允许复制，即使得到确认，也不能当作随包分发授权。本次没有联系作者或保存远程关卡数据。
- 递归检查工作区的 `.gdlvl`，只有 Grand Arena 原图和成品，尚无 `The Vermin Queen.gdlvl`。检查本地 GD 2.2091 可执行文件，确认含原版 `Export Level` 字样；本次未启动游戏、确认复制按钮或操作存档。下一步由用户提供从 **My Levels → Export Level** 得到的原作可编辑副本，或作者直接提供的等效文件，并确认作者允许改编与随模组发布。
- 只读对照 `maps/grand-arena/README.md`、`tools/community-arena.mjs`、`src/ArenaMaps.cpp`、`src/MatchClient.hpp` 和 `mod.json`：旧生成器绑定 Grand Arena 原始文件，不直接套用固定裁切规则；新图先做独立离线成品，再接入内置地图编号和包内资源。运行 `node --test tools/community-arena.test.mjs`，现有地图生成器 4 项基线测试通过；不代表新地图已有成品或通过测试。待收到授权与源文件后核对实际对象、裁切边界、出生承托和触发器依赖，再安排双端实机验收。

## 2026-12-06｜v0.21.0 内置 BD Vermin Colosseum

- 用户提供 `The Vermin Queen 2.gdlvl` 并确认已取得 YoReid 同意。副本来源字段对应 `113710225`，SHA-256 为 `3c52961cdf2f3db107856c5af934558e62be9819e470167543b09e7974645396`。`tools/vermin-colosseum.mjs` 使用独立裁切规则，取原编辑器范围 `x=12090..13020, y=570..1110`，平移 `(-12045,-600)`。保留 250 个石地板美术对象和 536 个树木对象，重绘静态拱廊，添加镜像低台和封闭边界。成品共 1,156 个对象，不包含 Boss、特殊 Orb 或原作伤害机关。原始副本保持原哈希。
- `src/Arena.cpp`、`src/ArenaMaps.cpp`、`src/MatchClient.cpp`、`server/arena-room.mjs` 和 `mod.json` 将地图接入准备页及打包资源。中继和客户端使用同一对世界重生点 `(180,225)`、`(840,225)`。竞技场协议版本为 18。可编辑成品、内置资源和离线报告位于 `maps/vermin-colosseum/`。选图与验收步骤见 `docs/LAN-SETUP.md`。
- 生成器离线验证通过，检查原版压缩格式、普通 Cube Platformer、承托、镜像碰撞和装饰无碰撞。将旧的 280 字节试验版 Orb 测试夹具更新为当前 264 字节协议。中继、UDP 联机和旧地图生成器共 36 项测试通过。Windows Release 和 Geode 打包成功，包内有两张社区地图资源。`.geode` SHA-256 为 `c58fa6081eb248a6740ff0e73b6d56a9bbc10fe74d7fc627f308e35a3823f7d8`。
- 本机隔离房主首次启动缺少 Geode Loader 资源，复用既有 v6.1.0 测试资源后启动成功。实际画面确认 BattleDash 主菜单、LAN Rooms 与 Ready Room，房主成功建房。用户按 Esc 停止桌面自动操作。尚未确认新图选项和客机进房，双端载入、出生、低台手感与重赛待实机验收。房主日志为 `.tools/game-v621-colosseum-Host/geode/logs/Geode 2026-12-06 14.49.24.log`。

## 2026-12-06｜启动斗兽场客机

- 按用户要求从 `.tools/game-v621-colosseum-Guest` 启动独立客机档案，用于同机双开验收。确认现有房主与新客机的 Geometry Dash 窗口均可响应，客机日志 `Geode 2026-12-06 14.52.19.log` 确认加载 BattleDash v0.21.0。待验收客机进房、双端开局和地图碰撞。

## 2026-12-06｜v0.21.1 移除 BD Vermin Colosseum

- 按用户要求从选图、客户端加载、联机中继和 `mod.json` 资源中移除 BD Vermin Colosseum，只保留 **BattleDash Arena** 和 **BD Grand Arena**。更新 `src/Arena.cpp`、`src/ArenaMaps.cpp`、`src/MatchClient.cpp`、`src/MatchClient.hpp`、`server/arena-room.mjs` 与使用说明。竞技场协议升至 19，避免与仍有该图的 v0.21.0 混用；中继拒绝已撤下的地图编号 2。
- 改编成品、生成器及两端的旧地图缓存已从活动路径撤下，移入 Git 忽略的 `.tools/retired-v0210-map/`。用户提供的原始 `.gdlvl` 和正式 Steam 游戏存档未改动。两套关闭的隔离测试实例已换装 v0.21.1，未启动游戏。
- Windows Release/Geode 打包通过，34 项自动测试通过（包括旧协议拒绝、已撤地图编号拒绝、Grand Arena 正常切换）。检查 `.geode` 仅含 Grand Arena 的关卡资源，DLL 无撤下地图名称，中继脚本与源码一致。发行包 `build/release/BattleDash-v0.21.1-windows-x64.zip`；内含 `.geode` SHA-256 `df5ff1640c001bd5a1d962b315078db5a7335d3453a3716a19fd99aad34e6e7c`。待实机核对 **Change Map** 只显示两项及双端开局。

## 2026-12-06｜The Vermin Queen 2 对战地图规划

- 新建 [The Vermin Queen 2 对战地图方案](https://chatgpt.com/space/page_71e7538183e48191a3fe3f3ad7a9f24f)。记录随模组打包、双方重生点以及逐类验证 Orb 和 Portal 的要求。上次斗兽场裁切去掉了机关，且已从 v0.21.1 撤下，本次先确认适配整图还是集中竞技场。
- 核对附件存在和简报保存。已开始只读调查原版对象及其对局依赖。本轮未实施，待确认地图范围、逐类触发行为及双端实机验收。

## 2026-12-06｜v0.22.0 内置 BD Arena 67

- 根据本次附件 `BD arena 67.gdlvl` 改编，原始文件 SHA-256 为 `ffbe6bd1c2495578cf299def745910cf7c5d1e85ad11808517a8f8244aa23bb8`。`tools/arena-67.mjs` 保留原平台模式、全部 301 个原玩法及美术对象。5 颗 Orb 开启原生重复激活，4 道重力 Portal 和 18 个 Pad 保留类型、位置与属性。模组内去掉编辑器 Start Pos，增加青橙出生标记。编辑器出生为 `(1695,375)`、`(2685,405)`，转换成游戏世界坐标后为 `(1695,465)`、`(2685,495)`，分别位于两侧有承托且远离触发物的地面。`maps/arena-67/` 含可编辑 `.gdlvl` 和包内资源。
- `src/ArenaMaps.cpp`、`src/Arena.cpp`、`src/MatchClient.*`、`server/arena-room.mjs` 和 `mod.json` 接入地图编号 2。协议升至 20。增加倒置重力下的远端角色和阵营标记显示、跳跃方向及复活重力还原。地图机关仍由 GD 本地原生物理处理。
- Windows Release 构建与 Geode 打包通过，38 项自动测试通过，覆盖对象保留、出生承托、两端选图与中继复活。核对包内地图及中继脚本与工作区一致，`.geode` SHA-256 为 `1e47b53bbc81cdebedc0a773a124b20f448dadc9e0738e0dd4b91be164c5921c`。两个隔离实例均换装并启动。实机确认房主菜单有第三张图，能选中 `BD Arena 67` 并准备。用户按 Esc 停止电脑操作时尚未完成客机进房。双端实际出生、击杀复活、逐类 Orb/Pad 重复触发和两种重力 Portal 的表现待验收。

## 2026-12-06｜重新打开 Arena 67 客机窗口

- 房主实例仍在运行，使用现有 `.tools/game-v621-colosseum-Guest/BattleDashColosseumGuest.exe` 打开独立客机。检查到两个 Geometry Dash 窗口均可响应。客机进房、双端开局和机关验收仍待进行。

## 2026-12-06｜GitHub v0.22.0 发布准备

- 目标为 `Zhengfu200/BattleDash` 的 `main` 分支及 `v0.22.0` 标签。补齐远端 v0.20.1 记录，更新 `README.md` 和 `docs/LAN-SETUP.md` 的安装、选图和实机验收说明。以包含 BD Arena 67 的 `build/windows-2.2091/battledash.multiplayer.geode` 作为直接安装附件。
- 复跑 38 项自动测试并重新生成 Windows Release 模组包。比对包内清单、DLL、两份地图资源和三个中继脚本，均与本地文件一致。安装包大小为 35836464 字节，SHA-256 为 `e659253f798c23874578702aed3de3c8b1de03e99a9f841ad1f99578043b1ce8`。双端进图、复活和逐类机关表现沿用上节待验收项。
- 源码提交 `08d9012` 已推送到 `main`。GitHub 的 [v0.22.0 Release](https://github.com/Zhengfu200/BattleDash/releases/tag/v0.22.0) 已发布并标记为 Latest，标签指向该源码提交。从 Release 重新下载 `.geode` 后核对 SHA-256 与本地包一致。

## 2026-12-06｜v0.23.0 随机技能

- 开场三秒倒计时结束后，每 20 秒由中继独立为青橙双方等概率抽签。双剑、Mini Cube 和长剑持续 10 秒，无敌盾持续 5 秒。死亡期间继续计时，重赛重新计时。中继使用剑刃采样接触时刻判断有效技能，双剑单圈最多造成一次两格伤害，技能盾优先于右键盾。Mini Cube 将显示和剑击受击框缩至 60%，地图使用普通 Cube 物理。长剑保留剑柄位置，剑尖从 57 延至 82。
- `server/arena-combat.mjs` 与 `server/arena-room.mjs` 负责抽取与结算。`src/MatchClient.*` 和 `src/Arena.cpp` 在 264 字节回复中复用三个保留字段，协议升到 21。两端按席位显示相同的技能、时限、场内剑和盾环。说明与验收步骤已加入 `README.md` 和 `docs/LAN-SETUP.md`。
- 自动验证运行 `node --test server/arena-room.test.mjs server/relay-managed.test.mjs tools/community-arena.test.mjs tools/arena-67.test.mjs`，45 项通过，含 7 项技能回归，覆盖首次和连续刷新、补收快照、精确到期、两刃命中、缩小受击框、延长剑尖、连续格挡、死亡与复活、致命双倍伤害只加一分和重赛。Windows Release 构建成功，逐项比对包内 DLL、中继脚本及清单中的资源，两端隔离安装均与构建包一致。`build/windows-2.2091/battledash.multiplayer.geode` 为 35,840,115 字节，SHA-256 为 `5429f221de5abb0ae849f5f5509d28911552665aea1ccadfaa311c21061bb42f`。
- 实机双开日志 `Geode 2026-12-06 19.57.11.log` 和 `Geode 2026-12-06 19.57.13.log` 确认两端载入 v0.23.0，19:57:52 在 Arena 67 进入对局。随后出现连接丢失，两端在 19:59:06 于 BattleDash Arena 再次开局。实机截图 `.tools/skills-qa/pair-04.png`、`pair-14.png`、`pair-23.png` 分别核对双剑与长剑、双层无敌盾、Mini Cube 的双端画面，技能名称、归属和秒数一致；连续截图可见到期收起和下一次刷新。
- 待实机逐项验收：Arena 67 处于倒置重力且抽到 Mini Cube 时的画面、技能期间被击倒后的剩余时效及完整重赛。精确扣血、连续格挡和复活计时以中继自动化测试为依据。两台物理设备上的连接表现待验收。

## 2026-12-06｜v0.24.0 扩展随机技能与双开验收

- 随机池从四种扩至八种。四剑持续 5 秒，沿用跳跃挥剑，每次挥剑的四把剑各可独立扣一格血。自动攻击持续 10 秒，每 450 毫秒旋转一圈。超级速度持续 15 秒，水平移动速度翻倍。回血即时补至四格，满血时抽到也会消耗本次抽取。
- 中继在 `server/arena-combat.mjs`、`server/arena-room.mjs` 结算抽签与伤害。`src/MatchClient.hpp`、`src/MatchClient.cpp` 和 `src/Arena.cpp` 处理同步、显示和移动。竞技场协议 22 使用四位技能编号，保留协议 21 房间的原四技能抽取和编码。加速在原生水平移动更新时生效，以便实际位移与技能说明一致。
- 四个测试套件共 49 项通过。Windows Release 已构建。实机移动采样 `.tools/expanded-skill-poses.csv` 中正常与加速的第 90 百分位水平速度分别约为 313 和 621 单位/秒。
- 已关闭测速房间，重新打开房主和客机。两端日志 `Geode 2026-12-06 20.26.19.log` 与 `Geode 2026-12-06 20.26.21.log` 均记录加载 BattleDash v0.24.0，两个游戏窗口均响应。待玩家在双开对局中验收四剑逐刃扣血、地面自动攻击、加速到期和受伤／满血时的回血表现。

## 2026-12-06｜v0.25.0 像素爱心和圆形冲击波护盾

- 实际核对本机游戏图集后选用 `GJ_GameSheet` 的 `d_heart01_001.png`，着红色并保留像素描边。原候选 `gj_heartOn_001.png` 含绿色勾号。双方头像旁各显示四颗心，丢失的每格血各自触发一次左右分裂、弹开、淡出，持续 0.32 秒。复活和新回合按最新血量直接同步。
- 使用原版 `ringEffect.plist` 引用的 `square.png` 生成并复用透明像素圆环和定向圆弧。右键盾展开展示阵营色波纹，无敌盾增加金色脉冲。格挡按中继去重后的事件产生定向闪光和独立扩散波，普通盾消耗后波纹仍能播完。代码在 `src/Arena.cpp`、`src/ArenaHitEffects.cpp`，版本和玩法说明在 CMake、模组清单及 README 中更新。
- Windows Release 构建通过，四个既有测试套件共 49 项全部通过。两端安装包 SHA-256 均与构建包一致；房主和客机日志 `Geode 2026-12-06 20.54.10.log`、`Geode 2026-12-06 20.54.12.log`。实机录制 `.tools/heart-shield-qa/impact.gif` 显示最后一颗心碎裂、空血、复活四心和再次受击；`impact-guest.png` 可核对客机的剩余血量。`shield.gif` 显示右键盾的展开与消退。连续双心碎裂、回血技能和无敌盾连续格挡的完整双端动画留待实机逐项验收。

## 2026-12-06｜BD Arena 67 对战配乐

- 选用游戏自带的《Electrodynamix》（原版曲目编号 14），用快速电子节拍配合对战。`tools/arena-67.mjs` 现为联机地图和编辑器导出写入相同曲目，用原始关卡重新生成了 `maps/arena-67` 下的两个文件。
- `tools/arena-67.test.mjs` 校验联机资源的曲目编号和编辑器导出的 `k8`。四个既有测试套件共 49 项全部通过。重新打包并核对包内地图、两端安装包和两端运行时地图文件，确认房主、客机本地均有对应音轨。
- 下次重新载入 BD Arena 67 时生效。待实机试听两端的音乐播放及与战斗音效的搭配。

## 2026-12-06｜GitHub 发布 v0.25.0

- 本次发布覆盖八种随机技能、爱心 HUD、像素波纹护盾与 Arena 67 配乐。README 和安装说明切换至 v0.25.0，并补齐八种技能的时长。
- 本次 Windows Release 重新构建通过，四套测试 49 项通过，包内清单的版本、七份资源及 Windows DLL 均已核对。实机逐项验收情况见上方的 UI 与配乐记录。

## 2026-12-07｜v0.25.0 本机双开启动验收准备

- 将最新发行构建 `build/windows-2.2091/battledash.multiplayer.geode`（SHA-256 `D2DD1D5B984C667570528833C765FC85FD3D22C4DE78FF9D243409B9D66D538A`）同步部署至本机隔离房主 `.tools/game-v621-colosseum-Host/geode/mods/` 与客机 `.tools/game-v621-colosseum-Guest/geode/mods/`，避免使用上一轮未包含最新打包更新的旧哈希包。
- 按先后顺序分步启动 `BattleDashColosseumHost.exe`（PID `9024`）与 `BattleDashColosseumGuest.exe`（PID `14680`），规避 Cocos2d 同时冷启动崩溃。两个 Geometry Dash 窗口均正常创建且处于可响应状态。
- 启动日志 `.tools/game-v621-colosseum-Host/geode/logs/Geode 2026-12-07 17.58.47.log` 与 `.tools/game-v621-colosseum-Guest/geode/logs/Geode 2026-12-07 17.58.50.log` 第 88–103 行确认双端解压新包并成功加载 `battledash.multiplayer v0.25.0` 及全部对战钩子。
- 待用户实机操作验收：双端进房选图、BD Arena 67 的《Electrodynamix》配乐、四颗像素爱心碎裂与回血动画、右键盾与无敌盾冲击波、以及八种随机技能实战表现。

## 2026-12-08｜v0.25.1 Mini Cube 原生物理

- 按用户要求将 Mini Cube 从图标缩小改为原版 mini 形态。`src/Arena.cpp` 调用 `PlayerObject::togglePlayerScale`，由原版控制移动、首跳、Orb／Pad 和地图碰撞；二段跳按 mini 黄色 Orb 的 0.8 倍冲量处理。远端仍由同步位置显示轨迹，剑击受击框保持 60%。阵营标记按实际尺寸摆放。
- 每次原生移动更新前核对技能形态，复活时重新应用剩余技能，到期、结束对局及重赛恢复普通形态。版本提升至 v0.25.1，协议 23 隔离旧的仅视觉 mini 客户端；中继保留经典图尖刺。相关文件：`src/Arena.cpp`、`src/MatchClient.hpp`、`server/arena-room.mjs`、两份房间测试、`CMakeLists.txt`、`mod.json`、README 和安装说明。
- 原目录存在另一会话未完成的改动，本轮在独立 worktree `D:/Project/BattleDash-native-mini`、分支 `feat/native-mini-cube` 实施，未覆盖原目录源码或测试安装。
- 验证：最终四套 Node.js 回归 49 项通过，含协议 22 客户端被协议 23 房间拒绝。只读核对本机 GD 2.2091 `togglePlayerScale`（RVA `0x4fecb0`）写入 0.6 原生尺寸；`ringJump`（RVA `0x4f6f50`）的尺寸分支读取 0.8 浮点系数。Windows Release 构建及 Geode 打包通过；`python tools/verify-native-mini-package.py` 确认包内版本、DLL 和全部七份资源与工作区逐字节一致。安装包为 `build/native-mini/battledash.multiplayer.geode`，SHA-256 `693b4323ae9945c115cd489e9421d19682438057a846cda9b9fa5363f1c11412`。`git diff --check` 通过。首次配置因 CPM 下载超时失败，复制本机 SHA-256 匹配的既有 CPM 缓存后构建成功。
- 本机双开验收：将同一 SHA-256 安装包部署至隔离 Host 与 Guest 后启动，双方 Geode 日志确认加载 v0.25.1、协议 23，并于 11:03:18 从左右席位在经典图开局。画面确认双方已连接；日志记录两端二段跳，客机另记录原版地图 Orb 优先触发。用户已确认本机 Mini Cube 原生移动、跳跃和地图碰撞验收成功。实际双机 LAN 表现仍待验收。

## 2026-12-08｜GitHub 发布 v0.25.1

- 源码提交 `41a8ea9` 已推送至 `main`，带注释标签 `v0.25.1`。GitHub Release 已发布：[v0.25.1](https://github.com/Zhengfu200/BattleDash/releases/tag/v0.25.1)，唯一附件为 `battledash.multiplayer.geode`。
- GitHub 附件元数据为 35,843,263 字节、SHA-256 `693b4323ae9945c115cd489e9421d19682438057a846cda9b9fa5363f1c11412`。通过公开下载链接重新下载后，本地计算的大小和 SHA-256 相同。Release 说明已声明 Mini Cube 原生物理、协议 23 和双方必须统一安装 v0.25.1。

## 2026-12-08｜从 GitHub 同步 v0.25.1 源码

- 从 `Zhengfu200/BattleDash` 拉取 `main`，将本地分支从 `eb77fcb` 快进到 `8d169ea`。远端与本地草稿都修改了 `src/Arena.cpp`，因此同步前用 stash `6ffd415` 保存源码草稿和原日志，并将 12 月 7 日的验收记录补回本日志。
- 核对 GitHub 的 `main`、本地 `origin/main` 与 `HEAD` 指向同一提交，`mod.json` 为 v0.25.1。房间、中继和地图工具的四套 Node.js 测试共 49 项通过。双机 LAN 表现仍待实机验收。

## 2026-12-08｜v0.26.0 左右对阵准备页

- `src/Arena.cpp` 和 `src/ArenaAppearance.cpp` 将房主和客机固定在左右两侧，按原版图标库设置显示 Cube。中央使用原版 `GJ_versusBtn_001.png`，准备状态使用 `GJ_checkOn_001.png` 与 `GJ_checkOff_001.png`。点击本机状态行切换准备。
- `src/MatchClient.*` 和 `server/arena-room.mjs` 在协议 24 的 264 字节报文中同步席位外观和技能预览。预览选项为 None、Long Sword、Super Speed、Heal。准备时锁定，取消准备后可选择。中继按房间、世代和包序号确认选择。换图保留预览并清空准备，客机席位腾空后从默认选项开始。预览用于准备页，比赛沿用随机技能。操作见 `docs/LAN-SETUP.md`。
- Windows Release 构建和 Geode 打包成功。四套 Node.js 测试共 52 项通过，覆盖双向席位数据、锁定与取消、拒绝非法及乱序选择、换图、退出替换、超时和协议不匹配。`git diff --check` 通过。核对包内 Windows DLL、版本及七份资源。安装包为 `build/windows-2.2091/battledash.multiplayer.geode`，SHA-256 `0afbbd19113e224a136733ebe485429696e5e3e940f3749e3f76c87f00b72b61`。
- 同机隔离实例均加载 v0.26.0，日志为 `Geode 2026-12-08 14.50.52.log` 和 `Geode 2026-12-08 14.52.06.log`。已看到房主准备页的原版 Versus、未勾选图标、空客位及技能预览菜单，实机选择 Long Sword 后房主页面显示该选择。用户按 Esc 停止桌面操作。双端截图、勾选与取消同步、换图后开局及双机 LAN 仍待实机验收。

## 2026-12-08｜准备页双剑图标与行距

- 按截图标注从原版 UHD 图集 `GJ_GameSheet04-uhd` 的 `GJ_versusBtn_001.png` 提取交叉双剑，制成透明的 `resources/ui/battledash-versus-swords.png`。`mod.json` 将新图纳入安装包。`src/Arena.cpp` 缩小本机技能按钮、略抬高技能标题，并下移双方整行准备图标和文字，拉开控件间距。
- Windows Release 打包、`git diff --check` 和 52 项 Node.js 测试通过。已核对安装包中的透明双剑图片与源码一致。构建包 SHA-256 为 `cbd169a2322864d80708a05db561977275da0d0895aa3c52475c84d6bace16f7`。
- 隔离房主实例实机画面已确认透明双剑、缩小后的技能按钮和下移的准备行。用户按 Esc 停止桌面操作。新版按钮点选和双方同时在场的布局待实机复核。

## 2026-12-08｜v0.27.0 主动技能

- 准备页加入 Fireball、Laser、Homing Spike 和 Freeze Fireball，默认 None，使用 E 施放。火球与冰冻火球使用游戏原版火球图层，追踪尖刺使用原版尖刺。双方看到场内攻击和冰封，本机 HUD 显示自己的技能与 5 秒冷却。
- `server/arena-combat.mjs` 和 `server/arena-room.mjs` 统一结算穿地形攻击、格挡、伤害、冻结和冷却。每次施放最多结算一次命中。协议 25 沿用原有 264 字节前缀，在 344 字节包中同步施放确认、攻击和冻结状态，冷却只发给持有该技能的客户端。`src/MatchClient.*` 和 `src/Arena.cpp` 处理 E 键、防重复输入、场景特效、冻结的原地固定和私有 HUD。
- Windows Release 构建成功，核对 `.geode` 中的版本、DLL、八份资源和中继脚本。包 SHA-256 为 `45a4f2754ac74dc1e3570839e205d2a3ab70bd5bdbf8da238ae3ae9ca7458a50`。四套 Node.js 测试共 59 项通过，新增覆盖射程与方向、追踪到期、格挡、施放去重、传送、冻结、死亡和重赛。`git diff --check` 通过。
- 实机确认房主准备页列出全部四种技能，并可装备 Freeze Fireball。两端日志 `Geode 2026-12-08 15.29.17.log` 和 `Geode 2026-12-08 15.33.12.log` 显示加载 v0.27.0，并于 15:34:04 在经典图从左右席位开局。用户按 Esc 停止桌面操作。E 键实际施放、双端攻击画面、空中冰封与冷却可见性仍待按联机说明实机验收。

## 2026-12-08｜重新双开供主动技能验收

- 复用 `.tools/game-v6192-death-Host` 和 `.tools/game-v6192-death-Guest` 两套隔离实例。核对两端安装包与当前 v0.27.0 构建的 SHA-256 一致，依次启动房主和客机。两窗口均可响应，房主 PID 为 `31292`，客机 PID 为 `4588`。新日志分别为 `Geode 2026-12-08 15.39.44.log` 和 `Geode 2026-12-08 15.39.47.log`，均记录加载 v0.27.0。
- 窗口留给用户建房、选技和准备。E 键施放、双端特效及冷却可见性由用户操作验收。

## 2026-12-08｜v0.27.1 恢复移动与 Esc

- `src/Arena.cpp` 移除对战计时器注册的键盘委托。该委托占据 Cocos2d 的顶层输入位置，导致原版游戏收不到移动和 Esc。改为在键盘分发时检测对战中首次按下 E，再把所有键盘事件传给原版分发器。
- Windows Release 打包成功，59 项 Node.js 测试和 `git diff --check` 通过。安装包 SHA-256 为 `759ddc3eab8fd5faf9d2a05acd1d83f2a6e5fc32db3e943b84d80323edf4d906`。
- 第一套隔离房主出现历史已有的 Cocos2d 主循环崩溃，换用 `.tools/game-v621-colosseum-Host` 和 `.tools/game-v621-colosseum-Guest`。两窗口均可响应。Geode 日志 `Geode 2026-12-08 15.56.45.log` 和 `Geode 2026-12-08 16.01.58.log` 确认加载 v0.27.1 与键盘分发钩子，两端于 16:02:26 开局。用户按 Esc 停止电脑操作，实际移动、Esc 暂停及 E 施放待用户复验。

## 2026-12-08｜GitHub 发布 v0.27.1

- 将左右对阵准备页、四种主动技能和键盘分发修复纳入同一次发布。README 和联机说明指向 v0.27.1 安装包，源码发布至 `Zhengfu200/BattleDash` 的 `main`。
- 重新打包 Windows Release。59 项 Node.js 回归通过，核对包内清单、DLL、八份资源和三个中继脚本。发布附件 `battledash.multiplayer.geode` 为 35,885,061 字节，SHA-256 为 `99f11e2f1fdc0102fc5d730619d34719885779ebdbd63bcef62f21fc663a21cf`。本次发布沿用上一节的实机记录，移动、Esc 暂停及 E 施放待用户复验。

## 2026-12-09｜准备页左右选择器与滚动布局验收

- 准备页移除了中央交叉双剑图标，改为房主和客机各持一把朝向对手的默认银蓝剑。主动技能改为左右箭头循环选择，新增本地 `Default`／`Diamond` 剑皮肤占位。标题与关闭按钮固定，席位、准备状态和地图操作区放入可滚动面板。
- Windows Release 构建成功。包内版本 v0.27.2、DLL 和清单资源均与构建产物一致。59 项 Node.js 回归通过，`git diff --check` 通过。包大小 35,855,342 字节，SHA-256 `414bd065023214d8c819cb447e551d01b8b6d6436df798a4061f233bee05a12d`。
- 用户确认 v0.27.2 实机验收成功。相关视觉和交互改动已通过验收。

## 2026-12-09｜准备页头像与剑柄间距

- `src/Arena.cpp` 按对局默认剑的剑柄外缘和准备页头像的放大比例计算偏移。两席各向对手方向移剑 9.8 个界面单位，剑身维持原尺寸。
- Windows Release 构建成功，59 项 Node.js 回归和 `git diff --check` 通过。v0.27.2 测试包 SHA-256 为 `9491e303282a5db44af6ea51955180152cdfb499682772dded028a1b25e8e6b9`。
- 原隔离房主在完成模组加载前退出。改用 `.tools/game-v6192-death-Host` 和 `.tools/game-v6192-death-Guest` 顺序双开。日志 `Geode 2026-12-09 12.14.21.log` 和 `Geode 2026-12-09 12.14.23.log` 确认两边加载 v0.27.2。两窗口留给用户，间距由用户实机验收。

## 2026-12-09｜v0.28.0 宝剑皮肤

- `src/Arena.cpp` 在准备页加入 Default、Diamond、Ember、Moonsteel、Solar 和 Void 六款循环选项。双方从中继确认值读取剑名和外观，本机在确认后将皮肤写入 Geode 存档。等待确认、换图及准备时锁定自己的选择器。
- `resources/ui/battledash-sword-*.png` 以已确认的预览轮廓导出五张透明图。统一剑柄外缘、护手和剑尖坐标，沿用准备页的头像间距。准备页和对局复用同一渲染，双剑和四剑继承装备皮肤，长剑只伸长剑刃。伤害、碰撞和转速沿用现有战斗逻辑。
- `src/MatchClient.*` 和 `server/arena-room.mjs` 将协议升至 26。在 344 字节前缀后追加 8 字节，客户端发送皮肤 ID，中继返回固定席位顺序的确认值。复用房间、世代和包序号校验。换图、复活和重赛保留确认的皮肤，协议 25 与 26 通过现有版本提示区分。README 和 `docs/LAN-SETUP.md` 已更新。
- 四套 Node.js 测试共 62 项通过，新增双端同步、非法编号、准备锁定、过期请求、换图、复活、重赛和版本差异覆盖。两端 Windows `MatchClient` 通过实际 UDP 中继核对恢复请求、确认状态、地图锁定、开局准备、版本差异和离房。`git diff --check` 通过。
- Windows Release 构建成功。核对 `build/windows-2.2091/battledash.multiplayer.geode` 的清单、DLL 和 12 份资源。包大小 35,862,133 字节，SHA-256 为 `b197217b65d19b8c7bbb8bff42875c31ee8f630563f60c10a9a1b0d0d5331664`。本机双开包与构建包一致，房主和客机均有可响应窗口，日志 `Geode 2026-12-09 14.14.16.log` 和 `Geode 2026-12-09 14.14.17.log` 均记录加载 v0.28.0。
- 待用户实机验收六款皮肤、双方画面和持剑间距，核对双剑、四剑、长剑及重新进游戏后的皮肤恢复。

## 2026-12-09｜Diamond 钻石剑素材重绘

- 用户确认六款皮肤已生效。按附图重绘 `resources/ui/battledash-sword-diamond.png`，使用青色直刃、连续晶格高光、阶梯护手和棕色缠柄。PNG 保持 148 × 64 的透明画布，剑柄和剑刃仍在第 48 列分割，适配准备页、普通剑和长剑共用的定位。
- Windows Release 重新打包成功。核对包内 PNG 与源文件逐字节一致，透明边缘与剑柄接缝检查通过。62 项 Node.js 测试和 `git diff --check` 通过。包大小 35,862,292 字节，SHA-256 为 `091868a4558a44e9b0764ece5688a8917286d7d308aec3c61c65df0755996ede`。
- 房主和客机均已启动，日志 `Geode 2026-12-09 14.24.12.log` 和 `Geode 2026-12-09 14.24.15.log` 确认两端载入 v0.28.0，两个实例解包的 Diamond 素材均与源文件一致。待用户实机核对新版轮廓在准备页、对局及长剑状态下的表现。

## 2026-12-09｜开发与验收分工

- 按用户要求更新根目录 `AGENTS.md`。Codex 完成代码后构建并部署模组，双开 Geometry Dash 的隔离房主和客机实例后交接。全部验收由用户操作并确认，启动日志仅用于确认加载。
- 本次变更涉及 `AGENTS.md` 和本交接日志。回读两处并检查文档差异，现有实机验收项仍由用户确认。

## 2026-12-09｜Ember、Solar、Void 动态剑效

- `src/Arena.cpp` 为 Ember 加入橙红火星和短焰弧，为 Solar 加入金色闪光和白金剑弧，为 Void 加入紫色碎片和双叉残影。准备页的粒子随双方席位一起滚动。对局用已同步的皮肤和挥剑位姿绘制最长约 0.12 秒的残影，沿用 v0.28.0 和协议 26。长剑按实际刃长绘制，双剑和四剑减少单刃粒子，自动攻击沿用连续旋转。冻结、死亡、传送、换皮肤、离房和重赛时清理对应的旧效果。
- Windows Release 构建和 Geode 打包成功，62 项既有 Node.js 回归和 `git diff --check` 通过。核对包内 DLL 与三张剑皮肤素材。构建包和两端安装包均为 35,868,408 字节，SHA-256 为 `974fb6e13c6063320567e70a6d97ee394e1904934c682af21884e4789a44d7da`。本次构建使用当前工作区，也包含已有的房间搜索等待时间修改。
- 依次启动隔离房主和客机，两窗口均可响应。`.tools/game-v6192-death-Host/geode/logs/Geode 2026-12-09 19.20.29.log` 与 `.tools/game-v6192-death-Guest/geode/logs/Geode 2026-12-09 19.20.33.log` 均记录加载 v0.28.0。待用户验收双方准备页与对局的粒子、短残影、技能叠加和状态切换后的清理。

## 2026-12-09｜v0.28.1 四向持续激光

- 按用户确认的规则，从施放点生成四道固定激光，最长保留 3 秒。四道共用一次接触判定，首次命中扣 1 颗心，右键盾和无敌盾可格挡，两种结算都会让四道光束消失。施放冷却仍为 5 秒。
- `server/arena-combat.mjs` 用 Cube 在光束轴上的投影检查接触，并扫描相邻有效移动样本。传送只检查落点，复活须先确认新位置。`server/arena-room.mjs` 和 `src/MatchClient.hpp` 将新版隔离为协议 27，复用原有报文，旧房间保留瞬发激光。`src/Arena.cpp` 按中继状态展示固定亮度光束，更新了 README 和联机说明。
- 四套 Node.js 测试共 69 项通过，覆盖延迟触碰、快速穿过、传送、到期边界、首次接触消失、双端同步、两类格挡、复活和版本兼容。`git diff --check`、Windows Release 构建及 Geode 打包通过。包内 DLL 和三份中继脚本核对一致。构建包和两端安装包均为 35,869,173 字节，SHA-256 为 `ff5352ee205f105b120bd0049b1c9a51e17a1c850cd8215f62ba05f2fc9da3c7`。
- 隔离房主和客机均已打开。两端启动日志 `Geode 2026-12-09 19.44.41.log` 和 `Geode 2026-12-09 19.44.45.log` 确认加载 v0.28.1。待用户操作验收双端光束、3 秒存续、首次命中和格挡后的消失。

## 2026-12-09｜BD Arena 91 新地图

- 根据用户提供的 `C:/Users/ROG/Downloads/arena 91.gdlvl` 制作 BattleDash 新地图 `BD Arena 91`。输入 SHA-256 为 `4051296f6fd401c253caefbbd9788ba5e461a7ae0edd01ac28d260ba3b1949e8`。新建 `tools/arena-91.mjs` 按固定源哈希生成，保留 199 个原关卡对象及机关属性，删除编辑器 Start Pos，新增两个 BattleDash 标记。输出文件位于 `maps/arena-91/`。
- 截图上的重生点标注不是关卡对象。按图中左右底部平台和清空校验，重生点编辑器坐标取 `(4425,195)`、`(5295,195)`；按现有导入坐标约定，运行时为 `(4425,285)`、`(5295,285)`。用户给出的原生 Platformer 对象，包括 Dash Orb `#4353`、各类 Orb、Pad 和充能对象均由原版对象数据与引擎保留。项目未为这些机关添加自定义替代逻辑。
- `src/MatchClient.hpp`、`src/MatchClient.cpp`、`src/Arena.cpp`、`src/ArenaMaps.cpp` 和 `server/arena-room.mjs` 注册第三张可选地图和双端重生坐标。协议号及模组版本提升至 28 / v0.28.2，旧协议无法选择新地图。`mod.json` 将中继资源和地图数据打入包。
- 相关文件：`tools/arena-91.mjs`、`tools/arena-91.test.mjs`、`maps/arena-91/README.md`、`maps/arena-91/BD-Arena-91.gdlvl`、`maps/arena-91/BD-Arena-91.level.txt`、`maps/arena-91/BD-Arena-91.transfer.json`、上述客户端/中继文件、`CMakeLists.txt`、`mod.json`。
- 验证：五套 Node.js 回归共 72 项全部通过，覆盖地图对象保留、Dash Orb 属性、重生点支撑及空隙、客户端包数据与中继坐标一致；`git diff --check` 通过。Windows Release 构建和 Geode 打包成功，包内已包含地图资源。构建包 SHA-256 为 `9197ef0382f323060ea16f73b0a33a0862d49cbe0f5956a64d5de801ef4452fd`。房主和客机隔离实例包与构建包相同。双开窗口均响应，启动日志 `.tools/game-v6192-death-Host/geode/logs/Geode 2026-12-09 21.33.03.log` 与 `.tools/game-v6192-death-Guest/geode/logs/Geode 2026-12-09 21.34.25.log` 确认加载 v0.28.2。
- 待用户实机验收：在准备页选择 **BD Arena 91**；验证左右重生；操作原版 Dash、Pad、Orb 和聚能机关；检查机关触发后的对战表现、受击复活、双端地图一致性和完整对局。启动日志仅证明模组加载，不代表地图和机关已实机验收。

## 2026-12-09｜GitHub 发布 v0.28.2

- 将协议 28、BD Arena 91、五款宝剑皮肤和四向持续激光更新推送到 `Zhengfu200/BattleDash` 的 `main`。代码发布提交为 `d0e6592`，注释标签为 `v0.28.2`。
- GitHub Release 已发布：[BattleDash v0.28.2](https://github.com/Zhengfu200/BattleDash/releases/tag/v0.28.2)。附件 `battledash.multiplayer.geode` 大小 35,870,776 字节，GitHub Release API 的 SHA-256 为 `9197ef0382f323060ea16f73b0a33a0862d49cbe0f5956a64d5de801ef4452fd`，与本机构建包一致。Release 最新版本指向 v0.28.2。
- 发布前五套 Node.js 回归共 72 项通过，构建包清单包含 v0.28.2 和 `BD-Arena-91.transfer.json`。README 与联机说明均已更新到 v0.28.2。Arena 91 的游戏内机关和完整对局仍待用户实机验收。

## 2026-12-09｜开发工作流与双开交接

- 新增 `docs/DEVELOPMENT-WORKFLOW.md` 并从 `AGENTS.md`、`README.md` 引用。流程沿用项目的回归、Windows Release 构建、包校验和本机隔离双开步骤，游戏内验收由开发者操作并确认。`.github/workflows/ci.yml` 在推送和 Pull Request 时运行同一套 Node.js 回归。
- 本地 Node.js 24.18.0 回归 72 项通过，`git diff --check` 通过。Windows Release 构建成功，核对包内清单、DLL、13 份资源及中继脚本，构建包和两端安装包的 SHA-256 均为 `53ab1c2d1004e2dba905479b0435dc1fc3b33b8b75f19973e80eb0190cfb03ad`。
- 先后启动隔离房主和客机，启动日志 `Geode 2026-12-09 23.39.08.log` 和 `Geode 2026-12-09 23.39.10.log` 确认两端加载 v0.28.2。两个窗口留给开发者，建房、加入、选图、准备、开局及游戏内功能仍待开发者操作验收。
- 首次 GitHub CI 暴露两个地图测试的环境依赖。`tools/arena-91.test.mjs` 改用仓库内的编辑器导出和随包资源，设置 `BATTLEDASH_ARENA_91_SOURCE` 时可额外从原图重新生成并核对。`tools/community-arena.test.mjs` 改为比较解压后的元数据和地图数据，同时校验交付文件的原生 Base64URL 填充。普通本地回归 72 项通过并跳过原图复核，提供原图后 73 项全部通过。

## 2026-12-10｜移除首张地图与四种主动技能粒子

- 准备页移除 BattleDash Arena，默认地图改为 BD Grand Arena，仍可选择 BD Arena 67 和 BD Arena 91。v0.28.3 使用协议 29，客户端和中继拒绝选回旧图。地图编号稳定，旧协议保留原有默认图和选图行为。
- 在双方共用的施放渲染中加入火球橙色火星、激光青白电光、追踪尖刺紫色碎片和冰冻火球浅蓝冰晶。粒子跟随已有施放状态更新，命中或到期清理，沿用现有伤害、冷却和碰撞规则。
- 相关文件为 `src/Arena.cpp`、`src/MatchClient.*`、`server/arena-room.mjs`、`server/arena-room.test.mjs`、`mod.json`、`CMakeLists.txt`、`README.md` 和 `docs/LAN-SETUP.md`。
- 完整 Node.js 回归在允许本机 UDP 后通过 73 项，另有 1 项需要原始 Arena 91 文件的可选检查跳过，`git diff --check` 通过。新增回归覆盖新版双端默认图、选图、拒绝 Classic 和协议 28 默认图。
- Windows Release 构建未启动，当前工作区缺少 CMake、Geode 构建配置和原隔离实例目录。待构建、核对包哈希并双开交接。待开发者验收剩余三张地图的选图和开局，以及四类技能在双方画面中的粒子与清理。

## 2026-12-10｜双开环境恢复与 C 盘空间

- 完整 Node.js 回归复跑通过 73 项，跳过 1 项需要原始 Arena 91 文件的可选检查。已在 D 盘工作区恢复 CMake、Ninja、Geode CLI、SDK、固定 bindings、构建依赖及两套空的隔离游戏实例。Node.js 中继二进制与许可证的 SHA-256 与项目配置一致。
- Visual Studio x64 Build Tools 与 Windows SDK 安装返回 0。按用户要求暂停构建和双开，复核 C 盘约剩 4.37 GiB，安装进程已退出。后续本地构建脚本将 TEMP 和 TMP 指向 D 盘的 .tools/build-temp，下载缓存和构建产物也位于 D 盘。Windows SDK 保留在系统目录。
- 待完成 Windows Release 构建、包内容和哈希核对、双端部署、启动及开发者实机验收。

## 2026-12-10｜v0.28.3 打包与隔离部署

- 使用 D 盘工具链及临时目录完成 Windows Release 构建。为本机解压的 nontype_functional 依赖修正一处 CMake 空参数引用，未改动仓库构建配置。73 项 Node.js 自动化回归已通过，1 项需要原始地图文件的可选检查跳过。git diff --check 通过。
- 核对模组清单、Windows DLL 和全部 13 份资源。构建包与房主和客机的安装包均为 37,345,266 字节，SHA-256 为 A599C4FC6D57CBE02379EEB31E278FB858E7D45D5025EA7A29D2AFA420FFEB15。
- 用户要求外网只走系统代理。发现 Geode 6.1.0 内置网络探测可能绕过代理直接连接。首次隔离出站规则因地址前缀无效未创建，修正后的防火墙配置未获授权。两端未启动，地图、粒子及对局均待开发者验收。

## 2026-12-10｜主菜单入口修复与双开交接

- 首次本机 MSVC 构建的 DLL 丢失了 Geode 静态钩子注册，房主启动日志显示尝试载入模组，但未启用主菜单钩子。CMakeLists.txt 为 MSVC 的 BattleDash 目标保留静态注册，重新链接后确认 DLL 含主菜单及对局钩子。
- Windows Release 重新打包成功。完整回归 73 项通过，1 项可选源图复核跳过，git diff --check 通过。核对模组清单、Windows DLL 和 13 份资源，两端安装包与构建包的 SHA-256 都为 371AA49241696439F45C594056D56BF0D874CF9ACF7A9BE1349838D6B205DAB9。
- 两端依次启动，启动检查时均有可响应窗口。交接后的进程复查显示房主仍在运行，客机已退出。房主 PID 23984 的 Geode 2026-12-10 11.49.09.log、客机 PID 3076 的 Geode 2026-12-10 11.49.28.log 均确认加载 v0.28.3 并启用 BattleDash 主菜单钩子。启动进程继承系统代理，按用户要求未加出站规则。
- 待开发者验收主菜单入口、同机建房与加入、默认图和三张图的切换，以及四种主动技能在双方画面的粒子和清理。

- 11:52 应用户要求重开隔离客机，PID 32332。Geode 2026-12-10 11.52.20.log 确认加载 v0.28.3 并启用 BattleDash 主菜单钩子，启动检查时窗口可响应。客机加入和对局功能待开发者验收。

## 2026-12-10｜Diamond 与 Moonsteel 动态剑效

- 用户确认上一轮移除首图及四个主动技能粒子的实机验收成功。
- src/Arena.cpp 为 Diamond 加入青色晶屑和多层细棱剑弧，为 Moonsteel 加入银蓝弧形微光和宽弧拖尾。两款共用已有的准备页粒子、对局剑弧、长剑比例、多剑粒子限额和状态清理逻辑。默认皮肤保持原表现。
- 73 项 Node.js 回归通过，1 项可选原图复核跳过，git diff --check 通过。Windows Release 构建成功，核对了 v0.28.3 清单、DLL 和 13 份资源，构建包和两端安装包 SHA-256 均为 6DE0CFC39A73A1BAC962BF878BEF272BDF02269E4EA6DA10B4EBDE0A7C07CEBB。
- 房主与客机依次启动并均可响应，Geode 2026-12-10 11.55.53.log 和 Geode 2026-12-10 11.56.06.log 确认本次构建加载。待开发者验收两款皮肤在准备页和对局双端的粒子、挥剑残影以及技能叠加表现。

## 2026-12-10｜v0.28.4 冰球、追踪尖刺和长剑调整

- 用户确认 Diamond 和 Moonsteel 动态剑效实机验收完成。
- 冰冻火球保留四向弹道和原速度，射程从 150 增至 1800 个游戏单位，飞行最长 4 秒。核对三张竞技场的对象坐标，最大单轴跨度为 1410 单位，射程可横穿任一竞技场。追踪尖刺速度从每秒 420 降至 210，持续时间仍为 3 秒。长剑的剑刃从普通长度的 2 倍增至 2.5 倍，剑尖距角色中心从 82 增至 94.5 单位，默认与皮肤图层、残影及碰撞使用相同长度。
- 涉及 src/Arena.cpp、src/MatchClient.*、server/arena-combat.mjs、server/arena-room.mjs、server/arena-room.test.mjs、版本清单和联机文档。协议升至 30，既有中继旧协议房间沿用原数值，报文布局保持一致。
- 76 项 Node.js 回归通过，1 项需原始地图的可选复核跳过。新增覆盖远距离冻结与超过 3 秒的弹道快照、尖刺半速及到期、长剑判定边界。git diff --check 和 Windows Release 打包通过，核对 13 份资源与 DLL。构建包及两端安装包 SHA-256 一致，均为 3A30336BBC4720EE0D6312334ABADF5D2D3F98CA46C5A61435B7C823B309EFD3。
- 两端窗口可响应，房主 Geode 2026-12-10 12.02.42.log 和客机 Geode 2026-12-10 12.02.55.log 均确认加载 v0.28.4。开发者确认本轮实机验收完成，涉及冰球射程、追踪尖刺减速与长剑加长。

## 2026-12-10｜v0.28.5 Super Speed 冲刺碰撞

- Super Speed 生效时，朝对手水平冲刺并发生身体碰撞扣半颗心。中继扫描相邻移动样本以检测快速穿过，持续接触只结算一次，分开后可再次命中。静止、传送路径和失效状态不产生冲刺伤害，普通盾及无敌盾沿用原格挡结算。
- 涉及 server/arena-combat.mjs、server/arena-room.mjs、src/MatchClient.* 和 src/Arena.cpp。协议 31 将既有血量字段改为半心单位，旧协议房间继续发送整心。双方 HUD 显示半颗心并按损失的半心播放碎裂，最后半颗心耗尽时沿用击杀和复活逻辑。
- 79 项 Node.js 回归通过，跳过 1 项需要原始地图的可选复核。新增覆盖持续贴住、分离再撞、跨样本命中、静止、传送、盾格挡、半心致死和双端同步。git diff --check 及 Windows Release 打包通过，核对 13 份资源和 DLL。构建包与两份安装包 SHA-256 为 F817A5BBC62C1D495BFA5E5A10998DBBAEFB7CE90047C72D53462AEDC9A1C0AC。
- 房主和客机均已启动且窗口可响应，Geode 2026-12-10 12.12.44.log 和 Geode 2026-12-10 12.12.47.log 确认加载 v0.28.5。待开发者验收 Super Speed 冲撞、双端半心显示、分开重撞、格挡及击杀结算。

## 2026-12-10｜v0.28.6 Super Speed 彩虹拖尾、隐形与边缘指示

- Super Speed 期间中继拒绝挥剑和施放主动技能，保留移动、半心冲撞和盾。双方绘制沿移动路径衰减的彩虹拖尾，冻结、死亡、传送和重赛时清理。
- 新增 10 秒随机技能 Invisible。角色隐藏，剑照常显示和攻击，隐形时隐藏角色队标及屏幕外位置指示。对手离开视野时，屏幕边缘用其方块图标标出方向，回到视野即隐藏。
- 涉及 src/Arena.cpp、src/MatchClient.*、server/arena-combat.mjs、server/arena-room.mjs、server/arena-room.test.mjs 及版本和说明。协议 32 启用新版技能规则，旧协议保留原技能池和攻击行为。
- 80 项 Node.js 回归通过，跳过 1 项需要原始地图的可选检查。新增覆盖加速时挥剑与施放被拒、冲撞仍扣半心、隐形持续 10 秒、加速结束恢复攻击。git diff --check、Windows Release 构建和包内 DLL 与 13 份资源核对通过。构建包和两端相同，SHA-256 为 86F8A71F7CE5AE4C8D977A79E024F423308DE3B54336D269243F4EF17DAF81AB。
- 房主和客机均已启动并可响应，Geode 2026-12-10 12.28.14.log 与 Geode 2026-12-10 12.28.17.log 确认加载 v0.28.6。双端彩虹拖尾、隐形角色与剑、边缘图标和完整对局待开发者实机验收。

## 2026-12-10｜v0.28.7 Super Speed 隐剑和彩色闪耀

- src/Arena.cpp 在 Super Speed 生效时通过已有 SwordView 隐藏双方角色的剑、剑粒子与残影，技能结束恢复。沿用彩虹拖尾的生命周期，为角色叠加循环变色、亮度起伏的发光方块图层。技能结束、冻结、死亡、传送和重赛时清理或重新锚定特效，协议仍为 32。
- 80 项 Node.js 回归通过，跳过 1 项需要原始地图的可选检查。git diff --check 和 Windows Release 打包通过，核对 DLL 及 13 份资源。构建包和两端安装包 SHA-256 均为 55A7C1F325DE31676B58D8D05AB52BAAECF92647BA5B56853AC9C583CDA1C49E。
- 房主、客机均启动且窗口可响应，Geode 2026-12-10 12.34.16.log 和 Geode 2026-12-10 12.34.19.log 确认加载 v0.28.7。待开发者验收加速期间双端隐藏剑、角色闪耀、彩虹拖尾及技能结束后的恢复。

## 2026-12-10｜v0.28.8 钻石剑蓝光与主动炸弹

- src/Arena.cpp 加深 Diamond 皮肤晶屑和剑弧的蓝色，并为 Bomb 加入弹体、火星以及引爆时的火光、冲击环和飞散粒子。
- 在准备页装备 Bomb 后，按 E 朝对手所在的一侧抛掷，倒置时沿角色的上方抛出。中继按内置关卡数据生成地形碰撞盒，扫描抛物线首次碰撞并同步爆炸点。爆炸半径 48 个游戏单位，只对范围内的对手结算一次 1 颗心伤害，护盾可格挡。2 秒内未碰到地形时弹体消失。协议 33 区分弹体与爆炸阶段，沿用同一施放编号及报文布局。
- 涉及 src/Arena.cpp、src/MatchClient.*、server/bomb-terrain.mjs、server/arena-combat.mjs、server/arena-room.mjs、server/arena-room.test.mjs、打包配置与联机说明。爆炸地形模型覆盖内置图中的方块、平台和已映射尖刺。
- 82 项 Node.js 回归通过，跳过 1 项需要原始地图的可选复核。新增覆盖三图出生点承托地形、抛掷与碰撞、爆炸点同步、伤害只结算一次、盾格挡及范围外无伤。git diff --check 和 Windows Release 打包通过。实测从包内资源读取三张图的地形，核对 DLL 和 14 份资源，两份安装包和构建包哈希均为 9DC7C9B49F24DA772B90852916066E1289234BA9827C71E4218FD776FFA9EB40。
- 房主与客机窗口均已启动并可响应，Geode 2026-12-10 12.47.10.log 和 Geode 2026-12-10 12.47.13.log 确认加载 v0.28.8。开发者确认本轮钻石剑蓝色特效和炸弹主动技能实机验收完成。

## 2026-12-10｜README 文件导览

- README.md 增加仓库文件导览，说明 C++ 客户端、Node.js 中继、地图素材、构建配置、测试工具和协作文档的职责。更新主动技能说明以区分炸弹的地形碰撞和其他四种技能，并区分 v0.28.2 下载链接与本地验收的 v0.28.8。
- 通过系统代理确认 haoma0621/BattleDash 是本地 origin，Zhengfu200/BattleDash 是其上游。仅更新 GitHub README 的推送请求未获批准，改动保存在本地。
- 核对导览内的相对链接及 git diff --check。此次只更新文档，实机验收状态沿用 v0.28.8。

## 2026-12-10｜v0.30.0 联机核心优化

- 按联机核心审查方案实施 v0.29 与 v0.30 优化，发布版仍是 v0.28.8。v0.30.0 协议 35 沿用 352 字节前缀，在末尾扩展为 376 字节，用独立输入确认号、服务器 Tick、快照序号、服务器毫秒时间及远端位姿世代标识区分输入和快照。协议 34 保留 352 字节报文。
- `server/arena-combat.mjs` 为协议 34/35 保存最多 500 ms 位姿历史。Super Speed 使用双方同一时间段内的相对轨迹检测碰撞，结果不依赖同一组移动样本的处理顺序。Bomb 使用爆点时的历史位姿判定范围与护盾，补齐超过原 100 ms 扫描窗的爆点伤害。协议 35 额外用历史姿态采样处理挥剑和追踪技能。
- `server/arena-room.mjs` 将协议 35 战斗结算从输入接收路径移至 60 Hz 中继 Tick，并用服务器单调时钟向两个席位广播同序号快照。输入和移动事件由每条请求采集。服务器延迟时每次最多补跑四步，超出部分跳过并前移 Tick。重赛重新初始化 Tick。
- `src/MatchClient.*` 将 60 Hz 更新启用于协议 34/35，对局外保持 20 Hz。调度按固定截止时间推进，不将新截止时间重置为本帧时间。协议 35 将服务器序号与客户端输入确认拆开，并在回合、生命或传送世代变化时清空远端缓冲。客户端依据服务器时间戳建立位姿采样时序，在 33 ms 缓冲位置插值，最多外推 30 ms。传送标志从 Geometry Dash 的 `m_wasTeleported` 变化生成。指数平滑系数 40 为默认，设置 `legacy-remote-smoothing` 可恢复 18。默认关闭的 `network-diagnostics` 每秒记录发送与回复频率、带游戏帧轮询的往返时间、到包抖动、回复年龄和序号缺口。
- 相关文件：`server/arena-combat.mjs`、`server/arena-room.mjs`、`server/relay.mjs`、`server/arena-room.test.mjs`、`src/MatchClient.cpp`、`src/MatchClient.hpp`、`src/Arena.cpp`、`mod.json`。
- 验证：Node.js 24.18.0 全部 86 项通过 85 项、失败 0 项，1 项因缺少 Arena 91 原始图跳过。新增覆盖同时间双人轨迹的到包顺序、160 ms 间隔下炸弹命中与盾、协议 35 固定 Tick 及向双方发送相同 Tick 和序号。Windows Release 构建及 Geode 打包成功，包内模组清单与三份中继脚本和源码一致。SHA-256 为 `E994D5FFDFB4806704FC15C24C27E7F8965F3B922B0E8DAF2ACA3EDBF4915AAA`，构建包和房主、客机安装包相同。`git diff --check` 通过。
- 隔离房主 PID 38244、客机 PID 21684 均有可响应的 Geometry Dash 窗口。两端 `Geode 2026-12-10 14.43.55.log` 确认加载 v0.30.0 和 BattleDash 对局钩子。现将窗口交给开发者进行建房、加入、选图、准备、开局、技能、命中、格挡、复活和重赛验收。双机 LAN、60 Hz 实测更新率、P95 位姿年龄及不对称延迟下的公平性均待开发者实机验收。

## 2026-12-10｜拆分竞技场客户端源码

- `src/Arena.cpp` 从 2,920 行缩减到 778 行，负责 PlayLayer 对局生命周期、每帧协调和共用同一局状态的输入钩子。关卡装配、房间入口、准备页、结算弹窗、HUD、角色特效、剑特效与主动技能特效由各自的 .cpp 实现。跨文件调用通过头文件声明，关卡绑定和房间弹窗的内部状态由各自实现文件管理。
- `src/MatchClient.cpp` 从 727 行缩减到 303 行，负责会话状态、输入意图与远端插值。报文字段、编译期布局校验、收发与验证集中到 440 行的 `src/MatchClientSync.cpp`。新增编译单元已列入 `CMakeLists.txt`，模块入口见 README 的文件导览。候选版本仍为 v0.30.0，使用协议 35。
- Node.js 回归 85 项通过，1 项因缺少 Arena 91 原始地图跳过。核对迁出的 46 个 C++ 方法体与原实现一致，`git diff --check` 通过。Windows Release 编译、链接、打包通过。包内清单、DLL、14 份资源及中继脚本与本地文件一致。构建包与两份安装包的 SHA-256 均为 `97BB7205ACD074DE2A3B4719765783DFEFAF0EE499201523B67F82F3EC08A18B`。
- 隔离房主 PID 40788 和客机 PID 16408 均已启动且可响应。房主日志 `Geode 2026-12-10 14.58.31.log`、客机日志 `Geode 2026-12-10 14.58.32.log` 确认加载 v0.30.0，主菜单、对局和输入钩子均已注册。建房、加入、选图、准备、开局、HUD、技能特效、结算及重赛待开发者实机验收。

## 2026-12-10｜发布 v0.30.0

- 源码已推送至 `Zhengfu200/BattleDash` 的 `main`。GitHub 标签 `v0.30.0` 指向发布提交 `1f58ac0`，安装文档指向新版下载。 [发布提交](https://github.com/Zhengfu200/BattleDash/commit/1f58ac0ad3008f3279d9e555fc297c82ebce1169)
- 发布提交的 GitHub CI 已通过，本地回归 85 项通过并跳过 1 项可选复核。GitHub 已将 v0.30.0 标为 Latest，附件 `battledash.multiplayer.geode` 为 38,179,266 字节，服务端报告的 SHA-256 与隔离双开使用的构建包一致。 [GitHub CI](https://github.com/Zhengfu200/BattleDash/actions/runs/48492678142) · [GitHub Release](https://github.com/Zhengfu200/BattleDash/releases/tag/v0.30.0)
- 发布说明记录了自动化、构建和双端加载结果。完整对局、双机 LAN 和端到端延迟待开发者验收。

## 2026-12-10｜v0.31.0 Jetpack 变身与双开交接

- 实现累计三次对方 Cube 剑杀后按 `X` 变身。其他死因保留进度，机会最多持有一次，使用后可重新累计。双方可同时变身并独立计时，20 秒到期后在当前位置恢复 Cube 和原血量。Jetpack 使用独立金心，受到 Cube 的有效伤害即死亡，对方得 1 分，随后按现有规则满血 Cube 重生。
- 协议 36 沿用 376 字节快照前缀，扩展到 544 字节，传输变身与发射请求、形态时限和火球位置。中继确认 1 秒发射间隔、首个碰撞及伤害。火球以每秒 900 游戏单位飞行，最长 2 秒，命中对手 Cube 扣 1 颗心，发射者到期或阵亡后仍继续飞行。协议 35 的报文尺寸保持 376 字节。
- 从本机原版图集核对出截图对应的 `fireball_01_001.png` 和 `fireball_01_color_001.png`，运行时沿用这两个帧并叠加橙黄火光和火星。三张图按实际使用的对象 ID 审核火球地形碰撞，补入 Arena 91 的轮廓块、锯片及动画危险物，并排除装饰和触发器。锯片和动画危险物使用服务器端静态碰撞体，精确边缘表现待实机验收。 [对象类型与尺寸目录](https://github.com/TalhaMudo/GDBuilderAI/blob/main/mcp/src/data/objects.json)
- 相关文件为 `src/Arena.cpp`、`src/ArenaAppearance.*`、`src/ArenaAvatarEffects.*`、`src/ArenaHud.*`、`src/ArenaSkillEffects.*`、`src/MatchClient*`、`src/ArenaLevel.hpp`、`server/arena-combat.mjs`、`server/arena-room.mjs`、`server/arena-room.test.mjs`、`server/bomb-terrain.mjs` 和 `mod.json`。
- Node.js 回归通过 91 项，1 项因未提供 Arena 91 原始文件跳过。新增 6 项覆盖重复解锁、非剑杀死亡保留进度、双人独立计时、一击死亡、火球续存与遮挡、冷却和协议同步。Windows Release 编译、链接、打包通过。核对包内 DLL、清单及 14 份资源，中继脚本与源码一致。构建包与两端安装包的 SHA-256 均为 `D7F025DD11245D340C99A9D3D5E1BF7189A734B05A4255766E2DCC674E947DFD`。
- 隔离房主 PID 37568 和客机 PID 36792 的窗口均可响应，`Geode 2026-12-10 16.57.32.log` 与 `Geode 2026-12-10 16.58.25.log` 确认加载 v0.31.0 并启用 BattleDash 主菜单钩子。建房、加入、选图、准备、开局、原版飞行及镜头、双端 HUD、火球手感和三图碰撞、伤害、计分、复活与重赛均待开发者实机验收。

## 2026-12-10｜v0.31.1 修复 Jetpack 变身位置

- 开发者在 v0.31.0 实机验收时发现，按 `X` 后 Jetpack 被移到地图外。核对 Geometry Dash 2.2091 的碰撞流程，飞行形态会在自由飞行关闭时受到原版传送门的纵向边界约束，变身时写回 Cube 坐标后仍会在下一次碰撞检查中被修正。 [原版碰撞检查](https://gd.tcbot.pro/2.2091/win/GeometryDash.exe/broma/fn/GJBaseGameLayer::checkCollisions)
- `src/Arena.cpp` 在进入 Jetpack 前保存当前自由飞行设置并打开原生自由飞行，切换后将位置写回平台物理和显示坐标。到期退出变身或阵亡恢复 Cube 时恢复此前的设置。`mod.json` 更新至 v0.31.1，联机继续使用协议 36。
- Node.js 回归通过 91 项，1 项可选原图复核因未提供 Arena 91 原始文件跳过。`git diff --check` 和 Windows Release 包构建通过，核对清单、DLL 和 14 项资源。构建包及两端安装包的 SHA-256 均为 `51DC3913D3F9AB0576AE8AAB6D81D750DF4222FB00BA4E673C4682633C8F50B7`。
- 隔离房主 PID 29908、客机 PID 28308 均可响应。两端 `Geode 2026-12-10 17.05.40.log` 和 `Geode 2026-12-10 17.05.41.log` 确认加载 v0.31.1 并启用主菜单钩子。待开发者复验按 `X` 时的双端位置、自由飞行、到期原地恢复及阵亡后重生。

## 2026-12-10｜v0.31.2 Jetpack 火球连发

- 按住右键连续朝当前准心发射，单击仍可发射一发。中继按 200 毫秒间隔结算。松键、窗口失焦或暂停时客户端撤回连发意图，持续按下信号在中继收到最后一次有效输入 150 毫秒后失效。已发射火球继续按原规则飞行。
- 协议 37 保留协议 36 的字段布局，使用 976 字节报文传输按住状态，并将快照容量从 6 个弹体或碰撞特效扩大到 24 个。协议 36 保留 544 字节报文和 1 秒单发规则。相关文件为 `src/Arena.cpp`、`src/ArenaLevel.hpp`、`src/MatchClient*`、`server/arena-room.mjs`、`server/arena-combat.mjs`、`server/arena-room.test.mjs` 和 `mod.json`。
- Node.js 回归通过 94 项，1 项可选 Arena 91 原图复核跳过。新增 3 项覆盖 200 毫秒边界、松键与输入过期、双方同时连发的弹体保留，以及协议 37 快照和混用版本处理。增量构建因本机 Ninja 的 MSVC 头文件依赖记录缺失而链接失败，清理并重编构建目标后 Windows Release 编译、链接及打包通过。核对 DLL、清单及 14 项资源，构建包与两端安装包 SHA-256 均为 `07ABE73A34481392428A8842F7642F3F58B71833A50359DCC3E4CF849E78B19D`。
- 隔离房主 PID 13624 和客机 PID 17948 均可响应。两端 `Geode 2026-12-10 17.17.52.log` 和 `Geode 2026-12-10 17.17.54.log` 确认加载 v0.31.2。待开发者实机验收按住右键连发、松键停射、移动准心和双端弹道同步。

## 2026-12-10｜v0.31.3 修复远端 Jetpack 缺少 Cube

- 开发者截图显示原生本地 Jetpack 带有 Cube，远端场景只绘制 Jetpack 外壳。`src/Arena.cpp` 为远端玩家增加单独的 Cube 图层，按原版 Jetpack 的 0.6 比例和局部坐标 (6, 4) 放置，沿用玩家配色、发光和载具的翻转、旋转、可见性。变回 Cube 后隐藏额外图层。
- `src/MatchClient.*`、`src/MatchClientSync.cpp` 和 `server/arena-room.mjs` 通过协议 37 的预留字段同步两个图标编号和水平朝向，报文仍为 976 字节。旧中继缺少外观字段时，客户端使用上次可见的 Cube 图标和原有的 Jetpack 图标字段。`mod.json` 更新至 v0.31.3。
- Node.js 回归通过 95 项，1 项可选 Arena 91 原图复核跳过。`server/arena-room.test.mjs` 新增双向图标和朝向同步、旧字段为空及非法图标编号的覆盖。`git diff --check`、Windows Release 洁净重编译和打包通过，核对 DLL、清单与 14 项资源。构建包和两端安装包的 SHA-256 均为 `F9046CDE769D08908DED7FB273F82B30392D13FA4A5B2FE87BC36DA0DF175BEC`。
- 隔离房主 PID 29528 和客机 PID 41272 均可响应，`Geode 2026-12-10 17.28.52.log` 与 `Geode 2026-12-10 17.28.54.log` 确认加载 v0.31.3。待开发者复验双方使用不同 Cube 图标时的乘坐位置、转向、倒置，以及到期和阵亡后的图层清理。

## 2026-12-10｜v0.31.4 同步 Jetpack 的实际朝向

- 开发者截图显示本机 Jetpack 转向后，对端仍朝另一方向。核对 Geometry Dash 2.2091 的 `PlayerObject::doReversePlayer`，平台模式转向更新玩家的左右朝向并翻转其角色节点，载具贴图自身的翻转标记不会同步变化。 `src/Arena.cpp` 改为读取原版平台模式朝向，同时镜像远端 Jetpack 和乘坐的 Cube。
- `src/MatchClient.*` 和 `src/MatchClientSync.cpp` 将位置、朝向、倾角和重力方向放进同一份远端姿态快照。转向或倒置时切换到新姿态的角度，避免跨两个朝向插值。变身与恢复时清除上一形态的插值样本，Jetpack 绘制直接使用已经插值的姿态。`mod.json` 更新至 v0.31.4，继续使用 976 字节的协议 37 报文。
- `server/arena-room.test.mjs` 扩展双向外观回归，验证两端在坐标相同的连续输入下仍能收到新朝向、倾角和倒置状态。Node.js 回归通过 95 项，1 项可选 Arena 91 原图复核跳过。`git diff --check`、Windows Release 洁净重编译和打包通过，核对 DLL、清单与 14 项资源。构建包及两端安装包 SHA-256 均为 `96699099AB659DEB1968D5D89EAE2143453D5101D10CF93278E8CEFB44799AE6`。
- 两端首次启动均确认加载，随后进程退出，未生成新的 Geode 崩溃日志。重新启动后隔离房主 PID 19776 和客机 PID 24284 均可响应，`Geode 2026-12-10 17.42.33.log` 和 `Geode 2026-12-10 17.42.34.log` 确认加载 v0.31.4。待开发者分别操作房主和客机，实机复验左右转向、急转、倾角、倒置和形态切换。

## 2026-12-10｜发布 v0.31.4

- 已将本版代码推送到 `Zhengfu200/BattleDash` 的 `main`。标签 `v0.31.4` 指向发布提交 `dbbc565`。README 和安装与联机说明已更新下载链接与协议说明。 [发布提交](https://github.com/Zhengfu200/BattleDash/commit/dbbc565b0cd7781bcbf6f71a87e6cb42a2f5b315)
- 本地 Node.js 回归 95 项通过并跳过一项可选原图复核，发布提交的 GitHub CI 通过。Release 已标为 Latest，附件 `battledash.multiplayer.geode` 为 38,185,147 字节。GitHub 附件摘要及重新下载后的 SHA-256 均为 `96699099AB659DEB1968D5D89EAE2143453D5101D10CF93278E8CEFB44799AE6`，与隔离双开使用的构建包一致。 [GitHub CI](https://github.com/Zhengfu200/BattleDash/actions/runs/48542502507) · [GitHub Release](https://github.com/Zhengfu200/BattleDash/releases/tag/v0.31.4)
- Jetpack 朝向的双端实机结果仍待开发者确认。

## 2026-12-11｜配置 BattleDash 版本日志 Agent

- 新增 [Copilot Agent](../.github/agents/battledash-release-log.agent.md) 和定期工作流。GitHub 的 Agents 定期自动化限于私有和内部仓库，BattleDash 通过 GitHub Actions 在公开仓库运行，每周一北京时间 10:17 检查最新正式版。
- 每个正式版按标签与前一正式版比较，汇总玩家可见改动、验证、待开发者验收项和最多三条带来源的改进建议。草稿 PR 的改动范围限于 [版本日志目录](release-log/) 内的版本 Markdown 文件。已有日志或同版开放 PR 时跳过。
- 使用 `gh aw compile release-log --strict --validate` 验证并生成锁定工作流。核对最新正式版为 v0.31.4、上一正式版为 v0.30.0。项目回归 95 项通过，1 项可选原图复核跳过。
- GitHub CLI 取得 `workflow` 权限后，已将源文件、生成的工作流和依赖锁提交到 [PR #2](https://github.com/Zhengfu200/BattleDash/pull/2)。仓库已允许 Actions 创建 PR，默认令牌权限保持只读。
- PR #2 已合入 `main`，合并提交为 `c17571b`。GitHub CI 通过，版本日志工作流为启用状态。 [GitHub CI](https://github.com/Zhengfu200/BattleDash/actions/runs/48680687616) · [版本日志工作流](https://github.com/Zhengfu200/BattleDash/actions/workflows/release-log.lock.yml)
- 首次手动运行已触发，在启动阶段因仓库缺少 `COPILOT_GITHUB_TOKEN` 结束。配置 [Copilot 凭据](release-log/README.md) 后重跑，确认生成正式版日志草稿并检查内容。此次只改 GitHub 配置和文档。 [首次试跑](https://github.com/Zhengfu200/BattleDash/actions/runs/48680741699)
- 开发者配置凭据后，第二次运行通过启动校验，但 Copilot 的自动选模未找到符合条件的模型。模型目录返回了 GitHub Copilot CLI 支持的 `gpt-6-luna`，因此在工作流中指定该模型并重新生成锁定文件。 [第二次运行](https://github.com/Zhengfu200/BattleDash/actions/runs/48681758234)
- 指定 `gpt-6-luna` 后已进入推理，Copilot 上游连续返回 HTTP 502，内置重试耗尽。工作流改用同一 Copilot 凭据下的 `claude-haiku-5.5`，并配置使用同一推理接口的 `claude-haiku-4.5` 作为备用。 [第三次运行](https://github.com/Zhengfu200/BattleDash/actions/runs/48682675721)
- Haiku 运行返回 HTTP 400。独立的 Copilot CLI 调用用相同仓库 Secret 通过，因此改用直接调用 CLI 的 [GitHub Actions 工作流](../.github/workflows/release-log.yml)。生成作业只读仓库，提交作业用仓库令牌创建草稿 PR，写入范围限于当前正式版的日志文件。 [Haiku 试跑](https://github.com/Zhengfu200/BattleDash/actions/runs/48683624089) · [CLI 验证](https://github.com/Zhengfu200/BattleDash/actions/runs/48684199224)
- 新工作流的生成、提交作业均通过，GitHub Actions 创建 v0.31.4 [草稿 PR #8](https://github.com/Zhengfu200/BattleDash/pull/8)，只新增 `docs/release-log/v0.31.4.md`。已核对 v0.30.0 比较基线、发布 CI 及待开发者验收项，并修正文中 Jetpack 解锁条件、Arena 91 可选复核与跨协议覆盖。 [端到端试跑](https://github.com/Zhengfu200/BattleDash/actions/runs/48684749341)
- 同版重跑检测到开放的草稿后跳过提交，未产生重复 PR。仓库 CI 通过，定时工作流在 GitHub 上处于启用状态，每周一北京时间 10:17 运行。首份日志待开发者审阅。 [重复运行验证](https://github.com/Zhengfu200/BattleDash/actions/runs/48685117448) · [GitHub CI](https://github.com/Zhengfu200/BattleDash/actions/runs/48684747862)

## 2026-12-11｜清理 GitHub 分支

- 删除 PR #2 的远程分支 `codex/release-log-agent`（`02347ff`）和 PR #8 的远程分支 `codex/release-log-v0.31.4-48684749341-1`（`3163c6c`）。删除前核对分支端点与 PR 合并时的头提交一致，并确认合并提交 `c17571b`、`48c0333` 均在 `main` 历史中。
- 保留 `main` 和 `the-new-branch`。v0.31.4 日志已通过 PR #8 纳入 `main`，位于 [版本日志](release-log/v0.31.4.md)。本次清理涉及 GitHub 分支和本日志，无新增实机验收项。
