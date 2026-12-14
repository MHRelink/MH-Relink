# MH3G-Relink 源码发布说明

MH3G-Relink 是社区修改版。上游作者为 khorne-hub，上游项目为 [3u-native](https://github.com/khorne-hub/3u-native)。

## 来源和署名

- 基线为 `3u-native` 的 `v1.0.2.1`（`e5727ee5adafeac73a2d207b2f37967504e8214f`）。玩法和图形模块选自 `v1.0.2.6`（`4762fafababc3042f4db713713777207233a6d3e`），见[模块说明](feature-modules.md)。触控和武器树以 3U 基线为准。
- 保留 [GPL-3.0-or-later](../LICENSE)、[附加条款](../ADDITIONAL-TERMS)、[第三方声明](../THIRD_PARTY_NOTICES)、英西文 README 的署名和许可证章节，以及启动时和设置中的原作者署名与项目地址。程序名标明修改版。
- 中文设置文本与 MHGU-Relink 的 `runtime/settings_locale_zh.h` 有共用内容。核对版本为 `cbf27f9992e0778cfe31190caa9898756491f40b`。保留 [MEKCCK](../android/app/src/main/assets/licenses/MHGU-Relink-MIT.txt) 和 [Rokk](../android/app/src/main/assets/licenses/MHGURecomp-MIT.txt) 的 MIT 声明。
- 中文字体使用 [SIL OFL 1.1](../android/app/src/main/assets/licenses/JetBrainsMapleMono-OFL.txt)。四个 `.dat` 是开源系统替代资源，见[来源](../mh3n/native/third_party/open_source_archives/PROVENANCE.md)和[校验清单](../mh3n/native/third_party/open_source_archives/MANIFEST.txt)。

## 发布范围

公开 `main` 从 2026-12-07 的独立快照 `352d010` 开始。只同步经核对的源码、构建脚本、配置、测试、文档、许可证和构建必需的资源。保留 Gradle wrapper、图标和字体文件。日版映射表记录地址范围及偏移量。

不要提交开发目录的 `.git/`、游戏镜像、提取数据、生成的游戏 C 代码及代码库、存档、签名文件、本机配置、日志、工具链、构建目录或成品。APK 和 PC 发布包需要单独检查。用户可用自己的游戏副本按[编译说明](../游戏代码编译说明.md)生成代码库。

## 发布前检查

在独立的公开仓库核对 `git remote -v` 和 `git status`。逐个暂存需要的文件，检查 `git diff --cached` 和 `git ls-files -ci --exclude-standard`。后者应无输出。`.gitignore` 不会移除已跟踪文件，也不会清理历史。新引入的代码和资源需要核实来源与许可。

本地提交后，从已检查的提交导出源码。以下命令在公开仓库根目录运行。

```powershell
git log --oneline origin/main..HEAD
git diff --stat origin/main..HEAD
New-Item -ItemType Directory -Force -Path .\dist | Out-Null
git archive --format=zip --prefix=MH3G-Relink/ --output=dist/MH3G-Relink-source.zip HEAD
Get-FileHash .\dist\MH3G-Relink-source.zip -Algorithm SHA256
```

解压检查文件和许可，在干净目录验证构建工具 ID 与相关测试。确认待推送的提交后，由维护者执行 `git push origin main`。若远端已有更新，先核对差异，避免覆盖他人的提交。
