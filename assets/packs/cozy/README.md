# 河湾 · 金枫午后

四张地表和一张砂岸贴图均为 256×256 RGB PNG，使用相同的世界尺寸平铺。初秋草地用晒暖的黄绿，林下铺橄榄褐色，青绿色水面上散落短波光，聚落地表采用浅土色。十四个 OBJ 配有同名 MTL，以 Y 为上轴，地块半径为 1。橘红枫树与蜜金枫树层叠成林，扇开的枝条托起五裂叶簇，几株橄榄绿冷杉穿插其间，红瓦小屋与带侧棚的暖灰顶农舍沿路布置。两种房屋使用圆角墙体、卷边屋檐和拱窗花箱，暖灰顶农舍另有低屋脊和双扇门。石组、芦苇和草花用于岸线与林缘。

## 参考与来源

- [Quaternius · Stylized Nature MegaKit](https://quaternius.com/packs/stylizednaturemegakit.html)（CC0）。参考其树木、花草与岩石搭配的环境设计，本包用分叉树干、错落树冠、岸石与草花组成林缘。
- [Quaternius · Medieval Village MegaKit](https://quaternius.com/packs/medievalvillagemegakit.html)（CC0）。参考其模块化屋顶、墙体和门窗的构造思路，本包用出檐、烟囱、木窗板和侧棚区分两种农舍。

上述素材仅用于设计参考。网格、材质与陆地纹理由项目脚本生成。水面、砂岸由项目使用 OpenAI 图像生成工具制作，见[岸线来源与制作方法](../../../docs/ART_PIPELINE.md#33-湖岸与河口布景)。

## 生成与评审

在仓库根目录运行 `py -3 scripts/generate_cozy_sample.py` 重建陆地纹理和原有模型，运行 `py -3 scripts/build_waterfront.py` 重建睡莲、莎草与卵石，然后运行 `py -3 scripts/preview_cozy.py` 生成 `.local/cozy_riverbend.png`。两个脚本使用 NumPy 与 Pillow。预览读取磁盘上的资源，使用七个相邻六边形、固定河道与村路、正交相机和偏暖的午后斜阳，按同一光向投下柔影。游戏内按共享的乡村布景表摆放装饰，通过主菜单 MATERIALS 切换主题。

## 四种基本地块样板

运行 `py -3 scripts/preview_basic_tiles.py` 可在 `.local/basic_tiles/` 生成四张独立 PNG（grass、forest、water、village）及总览图 `four_terrains.png`。四图使用相同的相机、尺寸和初秋斜阳，供核对纯地形轮廓、装饰比例和边缘出口。聚落六条小径通向六边中点，水系的浅滩和芦苇位于地块内部。

草地样板放置珊瑚红、金黄与紫色五瓣花簇（`wildflowers`）。水系使用三只 `duckling`，浅色尾波沿游向在样板中绘制。森林中央放置两只带乳白色背斑的 `fawn`。三种装饰模型均配有独立 MTL，花朵和动物只参与画面表现。

## 正式包与换包预览

本包的清单 ID 为 `cozy`。除上述地表和模型外，`ui/` 收录 18 枚 64×64 透明图标。金币色边框与奶油色图形呼应秋日地景，任务类型、失败和开放出口各有独立轮廓。图标、材质与网格均为项目原创。

运行 `py -3 scripts/build_art_packs.py` 重建两季界面图标及春日替换包。使用 `py -3 scripts/preview_art_packs.py` 可在 `.local/art_release/` 查看两季的 12 种地块及界面图标。两包共用[乡村布景](../../layouts/countryside.json)，清单和槽位详见[美术与接缝规范](../../../docs/ART_PIPELINE.md)。
