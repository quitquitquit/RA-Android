# RA-Android | 红警 Android 客户端恢复工程

本仓库保存 0.9.1 Traffic18 的可编译源码、测试 APK 和回归脚本。适用于 ARM64 Android 设备。游戏数据需从自己持有的游戏副本中提供。

**[下载测试 APK](apk/mobile-0.9.1-traffic18.apk)** · [SHA-256](apk/SHA256SUMS) · [恢复与构建记录](mobile-src/恢复说明.md) · [引擎审计](mobile-src/底层引擎审计.md)

## 请购买正版并自行导入游戏数据

这是非官方的社区引擎恢复项目，与 EA、Westwood 及上游项目没有官方隶属或背书关系。游戏名称仅用于说明兼容性，相关商标、画面、声音和其他游戏内容归各自权利人所有。

1. 建议通过 [Steam](https://store.steampowered.com/search/?term=Command+%26+Conquer+Red+Alert+2) 或 [EA](https://www.ea.com/games/command-and-conquer) 等正规渠道购买含《红色警戒 2》和《尤里的复仇》的正版版本。
2. 在电脑上安装正版游戏，按适用的许可条款使用自己持有的数据。安装本项目 APK 后，按启动界面的提示导入游戏文件。只安装 APK 无法完整游玩。
3. 请勿在仓库、Issue、附件或分支中上传原游戏文件、地图包、音乐、过场动画、序列号、原 APK 或第三方资源整合包。

仓库中的测试 APK 是本项目编译产物。程序使用的 SDL、字体与其他依赖遵循各自许可，见[第三方声明](mobile-src/THIRD_PARTY_NOTICES.md)与[字体许可](mobile-src/android/app/src/main/assets/OFL.txt)。源码许可不涵盖原游戏内容。已排除上游音视频测试样本，依赖这些文件的专项测试需要在本地另行准备。

## 项目来源

| 来源 | 与本工程的关系 |
| --- | --- |
| [YuriPlanet/vera20k](https://github.com/YuriPlanet/vera20k/tree/d76d7aa92a4098f652ff185f26790f86cef5ec24) | 开发者提供的原项目线索。链接指向本地参考快照，原手游具体分叉点尚未确认。 |
| [omarelarab/ra2-engine](https://github.com/omarelarab/ra2-engine/tree/a8cfdccfef8592c13a6517c3fb76d834b1534027) | 本次恢复实际采用的源码基线。保留[上游说明](mobile-src/README.md)、[许可](LICENSE)及[第三方声明](mobile-src/THIRD_PARTY_NOTICES.md)。 |
| 开发者保留的 Android 0.9.1 客户端 | 用于对照界面、资源和行为。原始提交历史已丢失，现有实现包含重新开发及新增玩法，未验证与原版逐项一致。 |

## 本恢复版具体做了哪些优化

下面记录相对于恢复初期的工程改动。底层世界模拟、原有战斗系统、解码和渲染框架来自上游。这里的改动集中在 Android 触控、行为修复和性能调优。

| 模块 | 主要修改 |
| --- | --- |
| 手机界面 | 中文名称与放置提示、编队和 HOME、同类选择、路径攻击、地图个人标记。双击小旗可移除。 |
| 互联网大厅 | 恢复登录和房间页面、上次登录信息及加密房间锁标识。客户端保留大厅连接配置，线上服务可用性需单独验证。 |
| 工程师与载具 | 多功能车维修模式、乘员武器与弹道、车尾下车后沿规划路径占领建筑。 |
| 战斗 | 巨炮强制攻击地面、攻击路线、部署朝向、辐射与超级武器建造限制。 |
| 经济与特效 | 矿场卸矿入口、战车工厂出口、维修动画、矿车铲斗粒子和宝石矿彩色特效。 |
| Crush13–14 | 重坦可压住敌方建筑并开火，每栋限一辆。敌军命中重坦时，建筑分摊坦克实际掉血的 50%，同次爆炸去重。这是定制玩法。 |
| Sector15 | 减少索敌内存分配，直接计算矩形建筑最近格。480 单位桌面模拟中目标校验值保持一致。 |
| Convoy17 | 按单车道前后顺序安排停车格，覆盖直路和无岔口弯道。 |
| Traffic18 | 终点前短时占道时保留移动命令，连续受阻后提高堵点代价，尝试绕行。 |

### 三个可复现的改进

- **建筑攻击与性能** — 原先每次寻找建筑最近格都需要生成占地格列表，现在对矩形直接计算最近格，等距时保持原来的顺序。对 153,664 个采样位置逐个比对。480 单位、60 逻辑帧、五轮 Windows 调试构建的耗时中位数从 1703 毫秒降至 1118 毫秒。这组数据不能直接推算手机帧率。见 [combat_space.hpp](mobile-src/engine/combat_space.hpp)。
- **窄路堵车** — 领头车原先会停在中间，挡住后车。现在按道路前后顺序匹配落位。直道四个方向原来每组只有 1 至 2 辆到达，调整后直道和弯道八组均为 5 辆全部到达。复杂岔路仍沿用常规分配。见 [group_move.cpp](mobile-src/engine/group_move.cpp)。
- **友军占道** — 终点空闲但途中被友车临时挡住时，普通陆地战车会保留约 3 个逻辑秒的移动命令。连续受阻时只在当次寻路提高阻塞格代价，再恢复原值。模拟中友车在 1.6 秒后离开，后车能继续到达；有迂回通道时可绕行。见 [world_loco.cpp](mobile-src/engine/world_loco.cpp) 和 [回归用例](ifv-check/repair.cpp)。

## Windows 构建

从仓库根目录执行。首次准备环境需要联网下载工具链。

~~~powershell
python mobile-src/setup_windows.py
python mobile-src/build.py
python mobile-src/verify.py
~~~

输出位于 mobile-src/out/mobile-0.9.1-test.apk。包名为 org.ra2.engine。本仓库中的 APK 使用本地测试签名。重新构建使用的私钥可能不同，安装前请备份重要数据。联机各方应使用相同版本。

## 验证范围

Traffic18 桌面扩展回归通过 406 项用例、34585 条断言。APK 已通过 v1、v2、v3 签名验证。手机实战表现与公网长局仍需验证。

[专项测试](ifv-check/run.ps1)和[扩展回归](ifv-check/audit.ps1)另需在仓库根目录准备 RA2 游戏数据及 toolchain 下的 LLVM-MinGW。仓库不含游戏数据、签名私钥、个人账号凭据或线上运维脚本。
