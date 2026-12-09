# BD Arena 91

这是由用户提供的 `arena 91.gdlvl` 适配的 BattleDash 地图。地图保留原关卡对象和属性，因此原版 Dash、Pad、Orb 与聚能机关交由 Geometry Dash Platformer 引擎处理。

| 文件 | 用途 |
| --- | --- |
| `BD-Arena-91.gdlvl` | 可在 Geometry Dash 原版编辑器导入的地图文件。 |
| `BD-Arena-91.transfer.json` | BattleDash 随模组加载的关卡对象和重生点。 |
| `BD-Arena-91.level.txt` | 展开的原版关卡字符串，供开发审查。 |

## 重生点

编辑器坐标为 `(4425,195)` 和 `(5295,195)`。BattleDash 运行时使用 `(4425,285)` 和 `(5295,285)`，分别对应左侧和右侧底部平台。

## 适配处理

- 移除原关卡的编辑器 Start Pos，避免覆盖 BattleDash 的阵营重生点。
- 加入 `BattleDash: Cyan Spawn` 和 `BattleDash: Orange Spawn` 两个隐藏标记。
- 保留 199 个原关卡对象，包括 Dash、Pad、Orb、聚能对象、装饰和碰撞属性。
- 运行时地图编号为 `3`，房主和客机必须使用 v0.28.2 或更新版本。

## 待用户验收

请在双开实例中选择 **BD Arena 91**，分别验证左右重生、Dash、Pad、Orb、聚能、受击复活和完整对局。地图导入、机关手感与联机表现由用户实机确认。
