# 花溪 · 春日果园

这是 Hexhaven 的春日主题。花溪的浅蓝水面衬出黄鸭，草地的珊瑚红、明黄和紫色花簇沿草甸成组生长。林地以粉色樱树和乳白梨树为主，深绿冷杉在树冠之间留出层次。青瓦小屋与灰紫屋顶农舍沿浅土路落座，保留圆润的屋檐、拱门和窗箱。

包内四张地表与一张砂岸贴图均为 256×256 RGB PNG，14 件立体装饰使用 OBJ 和同目录 MTL，18 枚界面图标为 64×64 透明 PNG。入口为 [manifest.json](manifest.json)。包内路径和材质依赖可随目录整体复制。

樱树与梨树使用独立树冠网格。房屋、动物、地被和岸边装饰沿用河湾包的原创模型比例，三套包共同使用 [乡村地块布景](../../layouts/countryside.json)。运行 `py -3 scripts/build_waterfront.py` 重建粉花睡莲、莎草和卵石。水面与砂岸的来源及平铺处理见[岸线制作方法](../../../docs/ART_PIPELINE.md#33-湖岸与河口布景)。原始设计参考见[河湾包来源记录](../cozy/README.md#参考与来源)。

从仓库根目录运行 `py -3 scripts/build_art_packs.py` 可重建本包和河湾包的图标。运行 `py -3 scripts/preview_art_packs.py` 可在 `.local/art_release/` 查看三套主题对照、各包的 21 种地块、界面图标。两个脚本使用 NumPy 和 Pillow。
