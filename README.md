# MH-Relink

MH-Relink 在 Windows 和 Android 上提供共用启动器。先选择 **MH3U / MH3G** 或 **MH4U / MH4G**。两个项目各自保留运行时、代码生成工具、设置和存档。

这是基于 khorne-hub 的 [3u-native](https://github.com/khorne-hub/3u-native) 和 [4u-native](https://github.com/khorne-hub/4u-native) 的社区修改版。本仓库整合了 MH3G-Relink 和 MH4G-Relink 的改动，新增 Windows 选择器、Android 启动页及双平台打包脚本。

**请使用自己的游戏副本。** 仓库只提供源码、工具、配置、测试及构建资源。游戏镜像、提取数据、从游戏生成的代码库、存档、签名密钥和安装包均不随源码提供。

## 源码与许可

| 目录 | 说明 | 许可文件 |
| --- | --- | --- |
| [mh3/](mh3/README.md) | 3U / 3G，含 `mh3/mh3n/` 和[游戏代码编译说明](mh3/游戏代码编译说明.md) | [GPL-3.0-or-later](mh3/LICENSE) · [附加条款](mh3/ADDITIONAL-TERMS) · [第三方声明](mh3/THIRD_PARTY_NOTICES) |
| [mh4/](mh4/README.md) | 4U / 4G，含 `mh4/mh4n/` 和[日版适配说明](mh4/README_4G.md) | [GPL-3.0-or-later](mh4/LICENSE) · [附加条款](mh4/ADDITIONAL-TERMS) · [第三方声明](mh4/THIRD_PARTY_NOTICES) |
| 根目录 | 共用启动器（`launcher/`）、`build.py` 打包脚本、`test_launcher.py` 与本 README | [GPL-3.0-or-later](LICENSE)；根目录原创部分亦按 [MulanPSL-2.0](LICENSE-MulanPSL-2.0.txt) 提供 |

本仓库整体（包含 Windows 压缩包与 Android 安装包）以 GNU 通用公共许可证第 3 版或更高版本发布，见根目录 [`LICENSE`](LICENSE)。`mh3/`、`mh4/` 及其中来自上游 3u-native / 4u-native 的代码与资源仍按各自目录的 GPL / 附加条款 / 第三方声明发布，不因根目录许可证而改变；根目录的共用启动器、构建脚本与文档为原创部分，同时保留 [木兰宽松许可证第 2 版](LICENSE-MulanPSL-2.0.txt)（二者兼容，随包分发时以 GPL-3.0-or-later 为准）。

完整对应源码：<https://github.com/MHRelink/MH-Relink>。发行包内的 `licenses/` 目录（Windows 各子项目与 Android 应用资源中）包含 GPL 文本、附加条款和第三方声明。

独立项目的文档、版本号和发布链接保留在各自目录。子项目文档中的根目录指 `mh3/` 或 `mh4/`。构建整合版时请在本仓库根目录运行 `build.py`。

构建完成后，在 `dist/` 里取对应平台的安装包。

Windows 解压 `MH-Relink-Windows.zip` 后运行根目录的 `MH-Relink.exe`。选择 3U / 3G 即启动 `MH3U/MH3U.exe`；选择 4U / 4G 即启动 `MH4G-Relink/MH4G-Relink.exe`，然后由原生 4U 程序继续选择美/欧版或日版。请保留两个游戏子目录。

Android 安装 `MH-Relink-Android.apk`，从桌面图标启动共用选择页。在应用文件目录中，3U 使用 `games/mh3u/`，4U 使用根目录，4G 使用 `games/mh4g/`。

Android 包名为 `com.mh.relink`。旧独立应用里的存档不会自动迁移。安装前请备份旧存档，再通过对应游戏的存档导入功能迁移。

## Android 触控

- **逐键切换**。长按齿轮进入布局编辑器，选中一个游戏按键或组合键，点 **按住生效** 切到 **点击切换**，然后保存。回到游戏，在该键上抬手一次即可保持按下，再点一次松开。滑到键外再抬手会取消这次操作。锁定标记也会显示在自定义图片上。切换布局或应用失焦会释放按键。
- **触控镜头速度**。在 3U / 3G 的 **控制** 或 4U / 4G 的 **操作** 页面调整，范围为 0.2–5.0 倍，默认 1.0 倍。狩猎时在空白处拖动，镜头按手指位移直接转动。默认速度下，横向滑过一个屏幕高度约转 92°。可同时用左摇杆移动，也可开启镜头平滑或仅右半屏控制。
- 现有布局可继续使用。`touch_layout.txt` 中的 `hold <key>` 按键配置随布局保存，`camera_speed` 控制触控镜头速度。摇杆、方向键和设置等功能键沿用各自的手势。

## 构建

使用 Windows，在 D 盘准备源码和依赖。需要 Python 3.10+、CMake 3.25+、Ninja 和对应平台的 SDL 3.4.18。`build.py` 使用已安装的依赖，Gradle 以离线模式运行。

- **Windows** 需要 Git Bash 和 llvm-mingw 20241217 UCRT x86_64。用 `LLVM_MINGW` 指定工具链根目录。
- **Android** 需要 SDK 35、Build Tools 35.0.0、NDK 27.0.12077973、JDK 17、Gradle 8.12 和已缓存的 Gradle 依赖。可设置 `RELINK_SDK`、`RELINK_JDK`、`RELINK_GRADLE` 和 `RELINK_CACHE`。缓存根目录默认为 `D:/Caches/MH-Relink`，其下的 `Gradle` 为 Gradle 用户目录，`AndroidUser` 为 Android 用户目录。
- **SDL** 默认从 `build/sdl3-win/out/`（Windows）和 `build/sdl3/out/`（Android arm64）查找。也可用 `RELINK_SDL3` 指向包含 `sdl3-win` 或 `sdl3` 的父目录。对应 `out/` 下应有 `lib/cmake/SDL3/SDL3Config.cmake`，以及 `bin/SDL3.dll` 或 `lib/libSDL3.so`。编译参数见 [Windows](mh4/scripts/build_pc.sh) 和 [Android](mh4/scripts/build_sdl3.sh) 脚本。

### 准备游戏代码

`build.py` 从 `build/game-code/<平台>/<版本>/recomp/<平台>/` 读取每个版本的代码库及同名 `.id`。平台为 `pc` 或 `android`，版本为 `mh3u`、`mh3g`、`mh4u`、`mh4g`。构建前会核对库内版本、工具 ID 和 `.id`，缺少文件或不匹配将停止打包。生成物仅保留在本机。

**此次更新为 4G 日版 1.2 汉化版新增了狩猎镜头入口。** 使用旧库时，请按下方 `mh4g` 命令为目标平台重新生成游戏代码库和配套 `.id`。单改 ID 无法添加入口。此次触控更新未更改 3U、3G 和 4U 的游戏代码库 ID。

已有匹配的本地库时可直接打包。首次从源码构建时，先将下列示例中的文件路径换成自己的游戏文件。在仓库根目录执行，`LLVM_MINGW` 指向本机工具链。

```powershell
$env:TEMP = $env:TMP = 'D:\Temp\MH-Relink'
New-Item -ItemType Directory -Force -Path $env:TEMP | Out-Null
$cc = "$env:LLVM_MINGW/bin/x86_64-w64-mingw32-clang.exe"
foreach ($platform in 'pc', 'android') {
    $options = @("--$platform", '--native', '--no-mods', '--cc', $cc)
    $out = "build/game-code/$platform"
    python -B mh3/mh3n/tools/build_game.py @options --dump D:/Games/MH3U/game.cci --out "$out/mh3u"
    python -B mh3/mh3n/tools/build_game.py @options --dump D:/Games/MH3G/game.cci --out "$out/mh3g"
    python -B mh4/mh4n/tools/build_game.py @options --profile mh4u --dump D:/Games/MH4U/update.cia --romfs D:/Games/MH4U/game.cci --out "$out/mh4u"
    python -B mh4/mh4n/tools/build_game.py @options --profile mh4g --dump D:/Games/MH4G/update.cia --romfs D:/Games/MH4G/game.cci --out "$out/mh4g"
}
```

### 打包与验证

```powershell
python -B build.py all       # 两个平台
python -B build.py pc        # Windows 选择器和两个独立程序
python -B build.py android   # 共用 Android 安装包
python -B test_launcher.py   # 实际点击 Windows 选择器，在隔离目录验证 3U、4U、4G
```

在 Linux 上使用支持 C++20 的 GCC 或 Clang 和 SDL3 头文件，可在仓库根目录运行触控回归测试。路径指向包含 `SDL3/SDL.h` 的目录。测试使用模拟触摸事件和内存，无需游戏文件或设备。

```sh
python3 -B test_android_touch.py --sdl-include build/sdl3/out/include
```

Android 默认构建 `relinkDebug` 开发包。保留原有签名配置才能覆盖升级已安装的同包名应用。
