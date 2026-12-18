# 溪谷 · 暖秋

这是 Hexhaven 首次启动时的默认主题，资源 ID 为 `valley`。在「设置 → 美术包」中可查看。主题使用 [21 种地块和两种湖岸布景](../../layouts/countryside.json)，使用相同的坐标、朝向和语义槽位。

- 4 张 512×512 RGB 地表按每世界单位一周期平铺。草甸以三叶草、草穗和雏菊为主，林下混有苔藓、蕨叶和落枫，水面为碧绿浅流，聚落使用嵌石土路。
- [稀有地标](../../../docs/LANDMARK_ART.md)另提供 9 件三角面 OBJ 及同名 MTL，覆盖 8 种地标，水磨坊与水轮分件，使用 `py -3 scripts/build_landmarks.py` 重建。
- 14 件基础三角面 OBJ 配同名 MTL。糖枫、金椴和云杉使用分层树冠。两种木构房屋分别使用陶瓦和石板瓦，屋顶有搭接瓦片、脊瓦和烟囱。另有睡莲、莎草、卵石、苔石、香蒲、两种花丛、带眼纹的小鸭和斑点幼鹿。
- 棋盘底图为 1024×768 RGB PNG，另附 18 枚 64×64 RGBA 界面图标。图标沿用项目的语义图形，以松绿、米白和铜金配色区分主题。

## 掌机分级模型

项目美术交付包 Valley-LOD-Delivery.zip 提供 `models/lod1/`、`lod2/`、`lod3/`，分别含 23 组同名 OBJ/MTL。原模生成脚本不负责重建这些文件。改动原模时同步检查简模与[交付清单](../../../docs/VALLEY_LOD_CHECKLIST.csv)，参见[接入与验证](../../../docs/VALLEY_LOD_VALIDATION.md)。

## 制作和验证

地表与背景由项目组使用 OpenAI 内置图像生成工具为本包制作。地表原图按四个等分区取样，裁去边界后缩放到 576 像素，以 64 像素余弦权重在两个方向混合相对边，取一个 512 像素周期。背景按 4:3 输出。水面已更新，新增 256×256 砂岸，见[岸线制作方法](../../../docs/ART_PIPELINE.md#33-湖岸与河口布景)。包内 PNG 为绘画资产的维护源文件。

模型和图标由项目脚本生成。网格与图标工具见 [art_mesh.py](../../../scripts/art_mesh.py) 和 [art_icons.py](../../../scripts/art_icons.py)。树木、岩石与农舍造型参考 Quaternius 的 [Stylized Nature MegaKit](https://quaternius.com/packs/stylizednaturemegakit.html) 和 [Medieval Village MegaKit](https://quaternius.com/packs/medievalvillagemegakit.html)（CC0）。从仓库根目录运行 `py -3 scripts/build_valley.py` 重建原有模型、图标和清单，运行 `py -3 scripts/build_waterfront.py` 重建三组岸边模型。运行 `py -3 scripts/preview_valley.py` 生成七块拼接图，运行 `py -3 scripts/preview_art_packs.py` 生成全部模板图。预览依赖 Pillow 和 NumPy，输出位于 `.local/art_release/`。

七块拼接图采用世界坐标采样地表和实际装饰落点。离线预览有柔影和抗锯齿，单块研究图还绘制了道路、浅岸和尾波。游戏的光照与接缝以运行时渲染为准。
