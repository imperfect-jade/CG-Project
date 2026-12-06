# 外部依赖

此处只存放项目确实需要纳入源码仓库的外部头文件与许可文件。Windows SDL2 开发包由构建脚本下载到本地并由 `.gitignore` 排除；掌机 SDL2 使用设备自带运行库。引入新的依赖时，先记录版本、来源、许可和用途，不引入现成游戏引擎。

当前依赖：SDL2 2.30.8，来源为 [SDL 官方发布包](https://www.libsdl.org/release/SDL2-devel-2.30.8-mingw.zip)，zlib 许可证，未修改。Windows 构建使用其 MinGW 头文件、导入库和 `SDL2.dll`；掌机交叉编译使用 Debian arm64 开发包，运行时使用设备 SDL2。`SDL_opengles2.h` 所带 Khronos GLES 声明用于跨平台编译，项目通过 `SDL_GL_GetProcAddress` 加载 GLES 函数。

`stb_image.h` 2.34，来源为 [nothings/stb 官方仓库](https://github.com/nothings/stb/blob/master/stb_image.h)，按文件内 MIT 许可使用，仅清理两处行末空格。SHA-256：`AF30E9245DF34EF3F59FAE58F1445DBAB6DB647715F6689889536E0BFADD22DF`。用于解码材质包的 PNG 地表纹理。

材质清单使用 [picojson v1.3.0](https://github.com/kazuho/picojson/tree/v1.3.0)，BSD 双条款许可见头文件。材质列表的内置中文名称使用 [Noto Sans SC](https://fonts.google.com/noto/specimen/Noto+Sans+SC) 的位图字形子集，[OFL 许可证](../assets/licenses/NotoSansSC-OFL.txt)。

MP3 背景音乐采用 [dr_mp3 固定版本](https://github.com/mackron/dr_libs/blob/dfbebc36e7a17a0f9511798c1bd77d96f0e74413/dr_mp3.h)，按文件末尾的 MIT No Attribution 许可使用，仅清理行末空白。

歌名点阵取自 Noto Sans SC（OFL），从字体本地生成 BMP 字符位图，见 `scripts/build_title_font.py` 和 `assets/licenses/NotoSansSC-OFL.txt`。
