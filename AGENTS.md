# Hexhaven 开发约定

本文件适用于整个仓库。开始任务前先读相关文档：[项目总指导](docs/PROJECT_GUIDE.md)、[玩法规则](docs/GAMEPLAY_SPEC.md)、[美术与接缝规范](docs/ART_PIPELINE.md)；按职责参考 docs/roles/。用户的新决定应同步写入相应正式文档。

## 实现顺序与平台

- 用同一份 C++17、SDL2、OpenGL ES 2 代码支持 Windows 和 TRIMUI BRICK PRO 原厂系统；本机快速迭代，每个可运行阶段尽早上掌机检查。
- 先迁入可构建的启动入口，再完成最小 GLES 管线、单块立体六边形、七块棋盘、放置计分；随后完善连续接缝、任务、创作模式、存档和资源包。保持每阶段可启动。
- Windows 发布目录要带齐运行所需 DLL；掌机用项目脚本交叉编译和部署。设备地址从参数读取。

## 模块边界

- src/game/ 只处理确定性的棋盘、地块、计分和任务，不依赖 SDL 或 GL；规则与数值以 docs/GAMEPLAY_SPEC.md 为准。
- src/scene/ 保存与 GPU 无关的数据；src/render/ 负责 GLES 绘制；src/assets/ 负责美术包导入与语义资源 ID；src/io/ 负责双模式存档、OBJ/MTL 和截图。
- 同类相邻边必须连成完整地形，异类边保持清楚分界。美术包只改变表现，不改变地块数据、分数或任务；存档不保存本机路径或 GPU 句柄。
- A 主责图形与平台，B 主责玩法与普通模式，C 主责创作、文件读写和资源包。改动跨组接口前先约定数据格式，并同步更新文档。

## 验证与仓库卫生

- 按改动范围运行 Windows 构建和相关自动测试；图形、手柄、文件及性能结论必须有掌机实测依据。记录失败原因，不把未运行的检查写成已通过。
- 公开文件不写个人路径、IP、口令或密钥。临时计划、概念图和工作草稿放在 Git 忽略的 .local/ 或 docs/superpowers/；不要提交构建产物、存档与设备日志。
- 新增第三方代码或美术时记录来源、许可和修改情况。README 保持适合公开仓库，具体实现状态以已验证结果更新。

## Git 提交

- 开始前查看工作区状态，保留他人未提交的改动。每完成一个可独立验收的阶段任务，就在本地提交；同一提交只包含该任务的代码、测试和必要文档。
- 提交前运行与改动相关的检查，执行 `git diff --check`，按文件或交互方式暂存，并审阅 `git diff --cached`；不要把临时文件、构建产物、存档或敏感信息加入提交。
- 提交信息使用 `type(scope): summary`，例如 `feat(render): add hex tile mesh`、`fix(device): bundle runtime DLLs`、`docs(git): define commit workflow`。常用 type：`feat`、`fix`、`docs`、`test`、`refactor`、`build`、`chore`；标题简短，必要时在正文说明原因和验证结果。
- 只做本地提交；推送由仓库拥有者完成。未经明确要求，不改写已有提交历史，也不执行推送、强制推送或发布。
