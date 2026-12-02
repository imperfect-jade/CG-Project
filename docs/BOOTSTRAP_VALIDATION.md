# Hexhaven 首阶段启动与输入验收记录

日期：2026-12-02。范围仅含最小程序、三项主菜单、两个占位模式与基础 GLES 管线。

## 本机

- Windows MinGW 构建成功；CTest 的 `core` 测试通过。
- 输出目录带 SDL2 与 MinGW 运行库；移除 MinGW PATH 后，`hexhaven.exe --smoke` 仍以 0 退出。
- 本机窗口截图确认三块立体六边形、模式标签和按键提示可见。

## TRIMUI BRICK PRO 原厂系统

- Docker 交叉构建得到 AArch64 ELF，应用包包含程序、配置、启动脚本和着色器。部署后程序 SHA-256 与构建产物一致。
- 设备上 `--smoke` 以 0 退出，SDL 视频驱动为 `mali`；GL vendor 为 Imagination Technologies，renderer 为 PowerVR Rogue GE8300，版本为 OpenGL ES 3.2。
- 从设备 Apps 列表启动后，菜单与占位画面稳定。实体左右键切换横排选项、A 进入、B 返回、Start 从菜单退出；选择 `EXIT` 直接返回原厂界面，未再闪过普通模式画面。
- SDL 输入事件记录显示：该设备实体 B 对应 SDL `A`、实体 A 对应 SDL `B`、实体 Start 对应 SDL `Back`。应用只在已实测的 `mali` 视频驱动下交换 A/B 的语义；临时事件记录代码已移除。

## 验证方式说明

通过 SSH 在原厂菜单运行期间直接后台启动图形程序，会与原厂菜单交替绘制，出现画面闪烁。正式画面与实体按键验收应从设备 Apps 列表启动。SSH 可用于部署、三帧启动检查和读取运行结果。

普通模式规则、创作编辑、存档、资源包、50 地块性能仍未实现或实测，本记录不覆盖这些后续阶段。
