# 外部依赖

此处只存放项目确实需要纳入源码仓库的外部头文件与许可文件。Windows SDL2 开发包由构建脚本下载到本地并由 `.gitignore` 排除；掌机 SDL2 使用设备自带运行库。引入新的依赖时，先记录版本、来源、许可和用途，不引入现成游戏引擎。

当前依赖：SDL2 2.30.8，来源为 [SDL 官方发布包](https://www.libsdl.org/release/SDL2-devel-2.30.8-mingw.zip)，zlib 许可证，未修改。Windows 构建使用其 MinGW 头文件、导入库和 `SDL2.dll`；掌机交叉编译使用 Debian arm64 开发包，运行时使用设备 SDL2。`SDL_opengles2.h` 所带 Khronos GLES 声明用于跨平台编译，项目通过 `SDL_GL_GetProcAddress` 加载 GLES 函数。
