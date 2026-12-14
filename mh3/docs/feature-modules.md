# MH3G Relink：独立功能模块

本次从 `khorne-hub/3u-native` 的 `4762fafababc3042f4db713713777207233a6d3e` 移植指定的 1.0.2.5/1.0.2.6 功能，保留本地既有日美版启动器、中文字体、单屏和道具触控。仅移植所列模块。基线为 `1.0.2.1`，当前应用版本见 [app_version.h](../app_native/app_version.h)。

## 玩法模块

各模块独立保存状态。`mh3n/port/src/mh3u_online.cpp` 仅负责分发，不实现血量、村任务、小怪、进食或等待的业务逻辑。公共头 `mh3u_feature_game.h` 只提供区域地址、指针检查和只读状态帮助函数。

| 功能 | 主要源码（`mh3n/port/src/`） | 独立构建选项，默认 ON | 运行设置 |
| --- | --- | --- | --- |
| 人数血量倍率 | `mh3u_hp.cpp/.h` | `MH3G_FEATURE_HP` | `monster_hp_1` 至 `monster_hp_4`、`monster_hp_village` |
| 港口接村任务 | `mh3u_village.cpp/.h` | `MH3G_FEATURE_VILLAGE` | `village_in_hub=on/off` |
| 小型怪物同步 | `mh3u_small_sync.cpp/.h` | `MH3G_FEATURE_SMALL_SYNC` | `sync_small_monsters=on/off` |
| 快速进食和饮用 | `mh3u_eat.cpp/.h` | `MH3G_FEATURE_EAT` | `eat_fast=off/on/faster` |
| 结束等待投票 | `mh3u_end_wait.cpp/.h` | `MH3G_FEATURE_END_WAIT` | `skip_end=off/ZL+ZR/...`、`skip_end_hold` |

构建选项登记在 `mh3n/native/src/platform/CMakeLists.txt`。例如在原有 CMake 配置命令后增加 `-DMH3G_FEATURE_SMALL_SYNC=OFF`，该源文件即不参与产品编译，接收钩子调用游戏原函数；其余模块继续工作。关闭功能后再删除对应 `.cpp/.h` 即可从产品构建中移除；维护测试也应移除相应头引用。默认配置保持所有模块可用，进食加速默认关闭。

- 血量倍率在下一次任务生效；全部倍率设为 1.00（包括港口村任务倍率）即为原值。村内村任务不缩放。房主广播倍率，客机验证消息大小、游戏标识和有限数值。只处理难度表已确认的 128 行。返回城镇时，只还原仍等于本模块写入值的行。
- 村任务模块只改变柜台列表，保留存档解锁条件。打开某等级列表后按 L/R 切换，再按一次返回港口列表。它不调用血量模块；血量模块也不依赖村任务模块。关闭时刷新港口列表。
- 小怪模块处理区域主人选举及自己接管的小怪网络接收；关闭时只撤销自己写入的所有权及标志，不接管游戏原本已标记同步的怪物。需要参与者都开启，联机通信仍使用现有平台服务。
- 进食模块不自动追加或删除用户金手指。已有速食技能和非原始动作速度优先，只占用空技能槽；关闭时只还原自己的写入。状态指针变化时不写旧指针。建议同类金手指与本设置二选一。
- 结束等待必须收到全员同意后才同时清零整数和双精度计时。关闭、更换组合键、任务块失效或切换任务时撤销旧投票，避免影响下一场。默认长按 ZL+ZR 一秒。

设置界面分别在 `app_native/settings_monster_hp.inc`、`settings_village.inc`、`settings_small_sync.inc`、`settings_eat.inc`，等待沿用原有设置行。编译排除某玩法模块时，其设置由 `Supports()` 隐藏。中文标题及帮助沿用 `settings_locale_zh.h`，不改变配置键。

## 布局模块

| 功能 | 主要源码 | 开关及边界 |
| --- | --- | --- |
| 血条避让 FPS | `app_native/hunt_bars.cpp`、`hunt_bars_avoidance.h` | 默认位置自动避让，玩家手动指定的位置优先；FPS 不显示时不调整 |
| 地图避让触控 | `mh3n/port/src/mh3u_touch_layout.h`，由 `mh3u_hud.cpp` 调用 | `[Controls] MoveHUD` / `hud_touch`；只有触控显示且空间足够时避让 |

两种布局各自计算，互不调用。地图避让支持美版宽屏缓冲区和日版原始 400 像素缓冲区；空间不足时保留原位，防止挤到画面左半边。没有为此启用尚未适配的日版美版宽屏渲染钩子。布局纯计算由 `scripts/test_hud_avoidance.cpp` 验证。

## 图形模块

| 功能 | 主要源码 | 独立回退 |
| --- | --- | --- |
| 顶点/索引数据复用 | `mh3n/native/src/gpu/native/vertex_reuse.inc` | `MH4N_VERTEX_CACHE_MB=0` |
| 已就绪图形管线复用 | 同目录 `pipeline_ready.inc`，以及 `pipeline_builder.cpp`、`compose.cpp` | `MH4N_READY_KEYS=0` |
| 多级渐远纹理 | 同目录 `mipmaps.cpp`，纹理解码/采样保持原有模块边界 | 设置 `[Graphics] Mipmaps=off`，或 `MH4N_MIPMAPS=0` |
| 最近纹理/采样器、页查询快速路径 | `native_gpu.cpp`、`vertex_reuse.inc` | 分别 `MH4N_RECENT_TEXTURES=0`、`MH4N_RECENT_SAMPLERS=0`、`MH4N_VC_PAGES=0` |
| 提前解析绘图命令 | 同目录 `pica_front.cpp/.h` | `MH4N_PICA_AHEAD=0`；保持上游默认关闭 |
| 渲染提交、复制和等待收敛 | `gpu/backend/`、`gpu/queue/`、纹理缓存及原生渲染器的既有边界 | `MH4N_RENDER2=0` 可统一回退使用 `Render2On()` 的快速路径，并不撤销所有底层优化 |

环境变量在进程启动后按调用点缓存，修改后应重启。`MH4N_RENDER2=0` 不替代顶点缓存和 Mipmaps 自己的开关。它们不改变玩法模块状态。图形仍需共享 GPU 资源、失效通知和提交顺序，维护时不能绕过这些正确性要求；模块拆分保留原调用及同步机制。

## 日版映射证据与边界

目标日版为 Title ID `0004000000048100`，ACG 代码 SHA-1 `e423ebb70e0fc07827597db25eee472f71a97bb7`；美版基准 SHA-1 `fa3c347c61a61ed85a163d24192e822d9e73948a`。区域地址集中在 `mh3u_feature_game.h`，未知日版地址返回 0，不借用美版地址。

| 用途 | 美版 | 日版 |
| --- | --- | --- |
| 帧调度 | `005920b0` | `005899d0` |
| 小怪网络接收 | `002dbc8c` | `002d95cc` |
| 柜台任务列表 | `00614bbc` | `0060bd60` |
| 难度表指针 | `00c394a0` → `00c384a0` | `00c2f608` → `00c2e608` |
| sQuest | `00c409d0` | `00c36b38` |
| 离线任务完成研究函数（正常运行不调用） | `0062a374` | `00621334` |

原始 ARM 指令比较允许已验证的分支与绝对地址重定位。帧调度比较 1584 字节、接收 1160 字节、任务完成 1260 字节均匹配；相关辅助函数也已交叉检查。任务列表 868 字节中三处对同一查询函数的调用映射已人工核对：`006303ec` → `00626f20`。日版任务记录字段差异由各自游戏原函数处理，模块不直接读取该字段。sEnemy/sGame/sLobby/sPlayer/sQuest/uEnemy/uPlayer 类大小一致。

原始指令比对记录仅在本地留存。地址核对不能替代安卓真机和多人联机测试。

## 构建器与验收

新增游戏钩子会改变代码库 ID。请按[编译说明](../游戏代码编译说明.md)与目标 APK 或 PC 包核对。若 ID 不同，请用配套工具和自己的游戏副本重新生成代码库，无需删除存档。

以下为移植时的验证记录。

- 真实玩法源码在独立 guest memory 中验证日美两版：全开、分别排除五项功能、全部排除，共七种构建，共 758 条断言。测试入口 `scripts/test_gameplay_modules.py --cxx <现有 Windows clang++>`。
- Vulkan 原生采样：23 个 case、3841 条断言通过，未跳过。其余图形 key/程序范围、网络同步、平台回归一起通过 CTest。
- 地图及 FPS 避让 15 条断言、新增中文标题与帮助 40 条断言，原道具滑动及单屏策略回归继续保留。
- Python 日版地址与构建器边界测试通过；Android ARM64 和 PC 源码编译通过。
- APK 沿用既有安装签名，包内构建器 ID、字体、native 库及更新提示删除结果另作发包校验。

没有安卓设备连接，尚未完成安卓触控/单屏/图形表现实测、实际多人任务同步验证或性能提升测量。不能用编译和内存夹具测试替代这些验收。
