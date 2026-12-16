# Hexhaven

面向 **TRIMUI BRICK PRO** 的原创三维六边形地块游戏，作为计算机图形学课程项目开发。项目借鉴六边形拼接的玩法思路，自行实现游戏规则、三维场景与 OpenGL ES 渲染。

> **项目状态：** Normal 规则版本 6 已接入种子开局、河流自动接湖、区域成长、任务与八种稀有地标。成就档案自动保存，对局手动存档尚未接入。创造模式已接入草坪入口和空白地图预览。本仓库的公开文档以 [玩法规则](docs/GAMEPLAY_SPEC.md) 为准。

## 游戏内容

- **普通模式：** 旋转并放置六边形地块，靠匹配边、扩大同类区域、完成数量任务和封闭旗帜区域获得分数与额外地块。
- **创造模式：** 选择“新建世界”或从“我的世界”的空列表进入空白地图。IJKL 移格、WASD 平移，方向键缩放和转镜，Y 切换辅助网格，Enter 将镜头移回光标，Esc 逐级返回。当前仅支持浏览，尚未接入地块放置、保存和自定义挑战。
- 两种模式分别存档，使用同一套场景数据与渲染器。

基础美术方向为温馨治愈的手绘感自然地景。地块按四类边缘组合，匹配边在画面中连接成连续地形；多套美术资源通过统一接口切换，不改变玩法数据。所有实际功能以代码和实机验证结果为准。

## 技术方向

| 部分 | 计划使用 |
| --- | --- |
| 语言与构建 | C++17、CMake、CTest |
| 窗口与输入 | SDL2 |
| 三维绘制 | 自行编写的 OpenGL ES 2 渲染代码与 GLSL |
| 目标平台 | Windows 开发预览、TRIMUI BRICK PRO 原厂系统 |
| 掌机构建 | Docker 中的 AArch64 交叉编译工具链 |

项目不使用现成游戏引擎。当前程序用自写 GLSL ES 着色器、VBO/IBO、深度测试和资源包清单指定的 G/F/W/V 地表材质绘制六棱柱。Normal 以全草地中心块开局，按种子生成当前块与下一块；右下角固定预览下一块，右上角显示分数。设计见 [Normal 模式设计](docs/NORMAL_MODE_DESIGN.md)。

## 稀有地标

从主菜单选择 **收藏图鉴**，用方向键在左侧两列四行中选择地标，右侧同步显示预览。锁定时只显示剪影与线索，解锁后可查看真实地块、名称和成就条件。按 B 或 Esc 返回主菜单。图鉴只读成就档案，不会消耗奖励或改变当前对局。

Normal 首次达成[地标成就](docs/RARE_LANDMARKS_DESIGN.md#首批地标)时，左上角依次展示解锁名称，每种奖励一块。右下角预告按实际发放顺序更新，奖励发完后恢复原预告。结算页列出本局新解锁的地标。

游戏每次成功落子后更新程序目录的 `player.profile`，记录永久解锁和三项累计进度。输入种子与随机新局使用同一份档案。重开或退出会保留成就，但不会保留未保存的棋盘。解锁新地标后，它从下一局开始参与随机抽牌。

## 设置与背景音乐

将 MP3 放入 [assets/music](assets/music/)，重新构建，掌机端重新部署后启动。播放器按文件名排序，播完最后一首后回到第一首，建议用 `01-`、`02-` 指定顺序。菜单和对局共享播放进度。**SETTINGS → MUSIC** 显示当前曲库。方向键选歌，A 或 Enter 从所选曲目开始。PLAYBACK 控制开关，MODE 切换单曲循环与顺序轮播，重启保留选择。**CONTROLS** 可查看掌机按键。

从主菜单进入 **SETTINGS → MATERIALS**，方向键浏览内置包，A（键盘 Enter）应用，B（Esc）返回。下方四个色样显示正在使用的地表。首次启动默认使用「溪谷 · 暖秋」`valley`。还可选择「河湾 · 金枫午后」`cozy` 或「花溪 · 春日果园」`orchard`。切换时，棋盘背景、地表、河岸、OBJ 装饰和下一块预览同步更新，可返回 Normal 继续同一局。游戏将选择保存在程序目录的 `selected_pack.txt`，下次启动优先使用。

## Windows 本机预览

需要 CMake、MinGW g++ 和 PowerShell。运行：

```powershell
.\scripts\setup-windows.ps1
.\build\windows\hexhaven.exe
ctest --test-dir build\windows --output-on-failure
```

首次构建会下载 SDL2 2.30.8 到 Git 忽略的 `third_party/`；已有同名压缩包时直接使用。CMake 将 `SDL2.dll` 与所需 MinGW 运行库复制到程序运行目录。菜单用左右键选择、Enter/空格进入、Esc 返回或退出。Normal 入口可继续本次运行中的对局、随机新局或逐位输入 8 位种子；覆盖已有对局前需确认。键盘操作为 WASD 平移、IJKL 逐格选位、方向键缩放与旋转镜头、Q/E 旋转地块、Y 切换任务标记高亮、Enter/空格放置、Esc 暂停/返回；方向键短按一步，长按连续变化。`hexhaven.exe --smoke` 绘制 19 帧，检查菜单、穿窗进场、棋盘、暂停和创造模式两条新建路径后退出。使用 `hexhaven.exe --menu-demo` 可自动巡览四个主菜单镜头，按键后转为手动操作。

## 掌机构建与部署

Windows 预览确认后，启动 Docker Desktop，再运行：

```powershell
.\scripts\build-device.ps1
.\scripts\deploy-device.ps1 -HostIp <DEVICE_IP>
```

若已为设备配置 SSH 密钥，可加上 `-IdentityFile <IDENTITY_FILE>`；密钥文件保存在 Git 忽略目录中，不纳入提交。

构建脚本使用 Docker AArch64 工具链生成 `build/device/hexhaven` 和 `build/hexhaven-stock.zip`。部署脚本只更新应用目录，不删除设备存档。从掌机 **Apps 列表**启动程序；通过 SSH 后台直接启动会与原厂菜单同时绘制，不适合检验画面。首阶段实机结果见 [启动与输入验收记录](docs/BOOTSTRAP_VALIDATION.md)。后续图形、输入与文件功能仍须逐阶段实机验证。

掌机 Normal 操作：左摇杆平移视角，右摇杆逐格移动候选块，方向键上/下缩放、左/右转镜，L1/R1 旋转候选块，Y 高亮任务区域，A 放置，B 打开当前阶段的简化暂停菜单。方向键支持短按和长按；占用或不邻接的候选位置标红且不可放置。候选块接触边以绿/红提示匹配，任务徽章预演剩余数量和达标收益。单块阶段的实机结果见 [Normal 演示验收记录](docs/NORMAL_DEMO_VALIDATION.md)。

浅色任务徽章用树、水滴、房屋区分地形。`≥` 表示至少，`=` 表示恰好，数字是还差的块数；旗帜图标旁的数字表示开放出口。右上显示总分，落子得分在地块上方浮现，右下展示下一块与余量。暂停时可查看种子与规则版本。

## 仓库结构

```text
src/app/              程序入口、模式、菜单与输入
src/game/             棋盘、计分、地块序列与任务
src/scene/            网格、实例、材质、灯光与相机
src/render/           OpenGL ES 绘制
src/assets/           美术资源包发现、导入与语义资源映射
src/io/               存档、OBJ/MTL 与截图
assets/               着色器、模型、纹理、界面与内置美术资源包
tests/                自动化测试
scripts/              构建与部署脚本
device/Apps/Hexhaven/  原厂系统应用启动文件
docs/                 公开设计、分工、验收与交付文档
```

生成的构建结果、存档、截图与本地工作草稿由 `.gitignore` 排除。资源和第三方依赖的许可将在加入时记录。

## 开发文档

- [项目开发总指导](docs/PROJECT_GUIDE.md)：目标、架构、里程碑、验收及协作约定
- [普通模式玩法与地块规则](docs/GAMEPLAY_SPEC.md)：拼接、计分、任务与资源分类的统一依据
- [稀有地标与永久解锁设计](docs/RARE_LANDMARKS_DESIGN.md)：首批八种地标及解锁条件，首个地标为纯聚落市政厅
- [Normal 模式运行与渲染设计](docs/NORMAL_MODE_DESIGN.md)：整局流程、种子、控制、任务顺序和占位纹理管线
- [美术资源与地块接缝规范](docs/ART_PIPELINE.md)：连续地形、多套美术资源包及导入接口
- [A：普通模式与图形基础](docs/roles/A_NORMAL.md)
- [B：界面设计与美化](docs/roles/B_UI.md)
- [C：创造模式与地图文件](docs/roles/C_CREATIVE.md)

目标是在 **2026 年 12 月 31 日前**完成课程演示所需的程序与材料。仓库许可证和第三方素材许可由小组在公开发布前确认。
