# BD Grand Arena v1

BD Grand Arena 随 BattleDash v0.19.0 发布，适用于 Windows x64、Geometry Dash 2.2091 和 Geode 6.1.0。

## 对局选图

房主在 **BattleDash → Host LAN → Change Map** 选择 **BD Grand Arena**。两端从各自的模组资源加载相同的关卡，待准备页显示地图名称后点 **Ready**。参见[安装与联机说明](../../docs/LAN-SETUP.md#内置地图联机)。

| 文件 | 用途 |
| --- | --- |
| [BD-Grand-Arena-v1.transfer.json](BD-Grand-Arena-v1.transfer.json) | 模组随包加载的关卡对象与双方重生点。 |
| [BD-Grand-Arena-v1.gdlvl](BD-Grand-Arena-v1.gdlvl) | 开发用原版编辑器源文件。 |
| [BD-Grand-Arena-v1.level.txt](BD-Grand-Arena-v1.level.txt) | 展开的原版关卡字符串，供开发审查。 |
| [layout.png](layout.png) / [layout.svg](layout.svg) | 碰撞与路线示意，使用编辑器坐标。 |
| [validation.json](validation.json) | 对象数量、坐标、离线检查和文件 SHA-256。 |
| [community-arena.mjs](../../tools/community-arena.mjs) | 从固定源文件重新生成地图和验证记录的脚本。 |

## 来源与改编

来源为用户提供且已确认改编许可的 **Grand Arena Showdown**，作者 **TheAstrality**，关卡 ID **104957364**。输入路径为项目根目录 `Grand Arena Showdown.gdlvl`。

输入 SHA-256：`93a3ee316d6106ae8ee54775ff04b6631c37c4a1707d16c4193036a7db094831`。原文件 225,728 字节、23,482 个对象；生成器会拒绝内容不同的输入，避免把另一版关卡套入这次裁切规则。

- 在原编辑器范围 `x=1200..2610, y=330..1065` 中，按对象层/组挑选主场地；不是简单保留矩形内所有对象。
- 保留原三层中央台、两侧三层侧台、地板与侧墙、4 个黄色跳球，以及 1,856 个源视觉对象。移除 21,512 个原对象，包括开场、波次、角色/重力切换、原终点与原触发器关系。
- 原“装饰层”实际含 24 个 `#216` 尖刺，连同同位置的 48 个 `#2041/#3042` 外观对象一起移除。属性 `96` 是 No Glow，不能据此认定为无伤害。保留的视觉对象及新增平台贴图统一加 `121=1`（No Touch）；碰撞由单独的 `#1/#83` 承担。
- 对保留对象统一平移 `(-1170,-240)`；右侧台及对应原装饰额外下降 60，使两侧碰撞镜像。删除原移动组，侧台固定，不再依赖原作脚本。
- 由 Robot 改为普通大小、默认重力、单人 Cube Platformer。两侧平台扩宽至 120，中央高台扩宽至 150，添加镜像中间踏板、落地回程台和两翼半层台。原地形的碰撞块显式隐藏，平台使用原作贴图，顶部补封闭碰撞边界。
- 原 4 个黄色跳球使用 `99=1` 允许重复激活。没有保留重力球、传送门、主动伤害机关或动态平台。
- 仅保留原初始配色，不移植波次灯效。使用内置音轨 `21`，不携带原自定义音乐/SFX 列表及播放脚本。

当前成品 **2,159 个对象**。体积与哈希以 `validation.json` 为准。原作视觉仍需实机检查是否遮挡角色或落脚点。

## 标记与路线

下面的两个重生点在开发源文件中用文字标记。生成器记录加过 90 的世界 Y 坐标，实际赛场隐藏这两条文字。

| 完整标记名 | 编辑器坐标 | BattleDash 世界坐标 |
| --- | --- | --- |
| `BattleDash: Cyan Spawn` | (270, 225) | (270, 315) |
| `BattleDash: Orange Spawn` | (1200, 225) | (1200, 315) |

中央三台中心为 `(735,195)`、`(735,285)`、`(735,375)`。地板中心 Y=105，左右墙中心 X=105/1365，顶部碰撞中心 Y=825。

左侧常规登台路线的平台中心依次为 `(270,195) → (390,240) → (510,285) → (630,330) → (735,375)`；右侧按 `x'=1470-x` 镜像。每步升高 45，平台间几何空隙不超过 30。下层回程台与外侧半层台提供返回和绕行空间；黄球可以辅助上升，但离线检查未模拟实际 Cube 起跳曲线。

## 实际执行的验证

```powershell
node --check tools/community-arena.mjs
node tools/community-arena.mjs
node --test server/arena-room.test.mjs server/relay-managed.test.mjs
```

- 生成器的 **12 组检查通过**，包括对象、出生点、路线、4 个可重复激活的黄色 Orb，以及包内地图数据的重生点与中继一致。
- 中继回归覆盖房主选图、无效地图编号、换图清空准备、重赛保持所选图和 UDP 开局。游戏内出生、Orb 显示和碰撞以实际操作验收。

重新生成默认输出到本目录，也可指定输入及独立输出目录：

```powershell
node tools/community-arena.mjs "D:\Project\BattleDash\Grand Arena Showdown.gdlvl" "D:\Project\BattleDash\maps\grand-arena"
```

生成器会更新本目录的 `.gdlvl`、`.level.txt`、`.transfer.json`、`layout.svg` 和 `validation.json`，不覆盖源文件。`layout.png` 是 SVG 的便捷预览；调整几何后需要重新渲染 PNG，或直接查看更新的 SVG。

## 待用户实机验收

| 项目 | 通过条件 |
| --- | --- |
| 选图与载入 | 准备页可选择 BD Grand Arena，两端加载同图。 |
| 左右出生与画面 | Left/Right 均从本方低台落地，未卡块；平台外观与落脚面一致，装饰不挡人物。 |
| Cube 与黄球 | 两侧能按常规路线登台、落地后能返回；各黄球可再次激活；向上穿过单向平台并正确落下。 |
| 边界与绕行 | 无意外伤害、出界或软锁；顶部/侧墙碰撞可理解，两翼与下层能够撤退返回。 |
| 联机与复活 | 双方被击倒后各回本方重生点，镜头、远端位置和 HUD 正常。 |
| 完整回合 | 达到至少 10 分且领先时结算；双方 Play Again 沿用此图，分数与状态重置；退出与再进正常。 |

反馈请包含对象编号/编辑器坐标（如果有报错）、左右阵营、操作顺序以及截图或日志。不能用这份离线示意图代替实机验收证据。
