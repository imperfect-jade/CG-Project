# Normal 种子开局与预览阶段验收

2026-12-02。范围：Normal 入口、种子生成与输入、20 块连续放置及补牌、四类占位纹理、右下角下一块预览。计分、任务和手动存档不在本阶段。

## 本机与双平台检查

- Windows MinGW 构建成功，运行目录包含 `SDL2.dll`、`libstdc++-6.dll`、`libgcc_s_seh-1.dll` 与 `libwinpthread-1.dll`。
- `ctest --test-dir build/windows --output-on-failure`：4/4 通过，覆盖种子黄金序列、非法放置、20 块耗尽、入口与八位输入、地形分组网格。
- Windows `hexhaven.exe --smoke`：SDL2/GLES 初始化、纹理加载、Normal 入口、放置、暂停及返回画面运行完成，无 GLES 错误。
- AArch64 交叉构建成功；同一 `test_session` 黄金测试在掌机运行通过。设备 `hexhaven --smoke` 完成，报告 PowerVR GLES 3.2，无 GLES 绘制错误。

## 掌机画面与操作

从原厂 Apps 列表启动后，玩家确认随机新局、G/F/W/V 占位纹理、右下角 NEXT 预览、右摇杆选格和连续按 A 放置补牌均正常。此次人工反馈未单独覆盖种子逐位输入、覆盖旧局确认及放完全部 20 块的画面；这些路径已有纯逻辑测试，但仍可在下一轮实机验收中补查。

## 当前边界

暂停菜单只提供“继续／返回主菜单”；本次运行可继续，退出程序后不恢复。没有计分、任务、Y 高亮和手动存档。正式规则与后续管线见 [Normal 模式设计](NORMAL_MODE_DESIGN.md)。
