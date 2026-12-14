# Codex-Whale-Pet

Codex-Whale-Pet是一个基于b站up主[@神宫凉子](https://space.bilibili.com/13737731)所做live2d形象的codex桌宠，大肥鱼会在你的桌面上陪伴你，使用codex工作时读取状态，查询额度，平时会自然呼吸晃动，随机摇头摆动

本项目是利用vibe coding对[@EussGaler](https://github.com/EussGaler)大佬所做[大肥鱼桌宠](https://github.com/EussGaler/WhaleMaid-for-Codex)的二次开发，内容管理很混乱。它不是采用 OSI 认可许可证的开源软件。


## 功能

- 单击人物查看 Codex 剩余额度，再次单击或结果显示3秒后收起；拖动不触发查询，锁定后仍可单击；
- 蓝白色右键菜单与独立额度面板，不改变人物尺寸或原有状态卡队列；
- 原生 Live2D 模型渲染与物理效果；
- 眼球、头部和身体跟随鼠标；
- 自动呼吸与自然眨眼；
- 显示思考中、工作中、请求批准、任务完成和任务失败，并显示配套动画；
- 点击查询剩余 Codex 额度；
- 自定义各工作状态对应配套动作
- 变身驾驶大肥鱼！利用vtube studio实现面捕对接，同步脸部动作
- 云朵状状态卡可显示在角色上方或左侧，随角色同比缩放且不会缩放或闪烁人物；
- 支持拖动、15%–200% 滑块缩放、锁定桌宠和清除提示；
- 自动记住上次退出时的窗口大小、位置、锁定状态和状态卡显示位置；
- 支持可关闭的开机启动、单实例运行和安全卸载；
- 本地读取 Codex 状态，但不会上传提示词、回复或文件内容。

## 平台支持

本项目在 GitHub 提供源码，需自行构建和准备运行资源。目前没有 GitHub Release 安装包或预编译程序。

- **Windows x64** 是当前主要开发和运行平台。以下步骤使用 Windows PowerShell 和 MSYS2 UCRT64。
- **WSL** 可用作 Codex 会话来源，桌宠仍运行在 Windows。必要时将 `WHALEMAID_WSL_SESSIONS` 设置为对应发行版的 Codex `sessions` 目录。
- 源码保留了上游的 Linux/X11 实现。本项目尚未验证原生 Ubuntu 运行。

## 系统要求

| 用途 | 需要准备 |
| --- | --- |
| 从源码构建 | MSYS2 UCRT64 的 GCC（支持 C++20）、Ninja、CMake 3.24 或更高版本、GLEW，以及同一工具链的 Qt 6.7 或更高版本（Widgets、OpenGLWidgets、OpenGL、Network、Test、WebSockets）。 |
| 显示 Live2D 桌宠 | 可用的 OpenGL 显卡驱动、Live2D Cubism SDK for Native 5-r.5，以及单独取得的“大肥鱼”Live2D 模型。 |
| 显示 Codex 状态 | 使用会在本机写入会话记录或桌面日志的 Codex 环境。Windows 会话默认位于 `%USERPROFILE%\.codex\sessions`，自定义 Codex 目录时可设置 `CODEX_HOME`。 |
| 查询 Codex 额度 | 已登录且可联网的本机 Codex，可用 `CODEX_CLI_PATH` 指定 Codex 可执行文件。 |
| 生成动作和表情 | Python 3，用来执行仓库中的 `prepare-deepseek-motions.py`。 |
| 使用面捕（可选） | 在同一台电脑上运行支持插件 API 的 VTube Studio，并使用摄像头或手机提供追踪输入。普通鼠标追踪可以独立运行。 |

## 准备 Live2D 模型

**仓库不包含“大肥鱼”模型文件或原始 ZIP，也不附带 Cubism SDK/Core。** 通过模型作者提供的渠道单独取得素材，并遵循作者的使用和分发条款。这个项目的动作、表情和面捕映射按“大肥鱼”配置。

1. 在原始素材中找到包含 `大肥鱼.model3.json` 的目录。将模型描述、`大肥鱼.moc3`、`大肥鱼.4096/` 纹理目录、`大肥鱼.physics3.json` 和 `大肥鱼.cdi3.json` 复制到 `src/desktop-app/Resources/WhaleMaid/`，保留原来的相对路径。
2. 在目标目录中将模型描述文件改名为 `WhaleMaid-runtime-v1.model3.json`。描述文件内容和它引用的文件名保持原样。
3. 将素材中的 `Animation/` 和 `Exp3/` 放进仓库根目录下的 `model-source/`。在仓库根目录运行下面的命令，把原始表情、适配动作和默认绑定写入运行资源目录。

```powershell
python .\prepare-deepseek-motions.py .\src\desktop-app
```

`model-source/` 和 `src/desktop-app/Resources/` 已被 Git 忽略。首次配置 CMake 前先放好模型，构建时会把模型、绑定和 SDK 着色器复制到程序输出目录。

## 构建与启动

按 [本机源码构建说明](SOURCE-BUILD-LOCAL.md#启动与构建) 配置 MSYS2 UCRT64、Qt 和 SDK 路径。从仓库根目录配置并编译后，可在同一个 PowerShell 窗口直接运行 `build-source\WhaleMaidPet.exe`。运行环境需能找到 Qt DLL、平台插件、编译器运行库和 Cubism Core。若 Qt 找不到 Windows 平台插件，可将 `QT_PLUGIN_PATH` 指向当前 Qt 安装的插件目录。本机使用 `build-deps/ucrt64/share/qt6/plugins`。

仓库里的 `start-source-pet.cmd` 用于本机已部署的 `build-preview/`。按维护说明准备该目录后，可以双击这个脚本启动。

## VTube Studio 面捕（可选）

1. 打开 VTube Studio，启用插件 API，使用端口 `8001`，并开启摄像头或手机追踪。
2. 在桌宠的右键菜单开启 **VTube Studio 面捕**，然后在 VTube Studio 中允许 **DeepSeek Desktop Pet** 插件连接。
3. 桌宠通过本机 `127.0.0.1:8001` 读取追踪参数，用于头部、眼睛、嘴部和身体动作。关闭面捕、连接中断或未检测到人脸时，会恢复鼠标追踪。

## 使用与隐私

- 单击桌宠查看 Codex 额度。右键菜单可调整大小、锁定位置、切换状态卡位置，以及打开 **状态表情设置**。
- 桌宠通过本机 Codex 会话记录和桌面日志推断状态。程序不会记录或转发聊天内容及命令内容。
- 面捕参数在桌宠与本机 VTube Studio 之间传输。额度查询由本机 Codex 处理，需要登录和网络。

## 项目结构

| 位置 | 用途 |
| --- | --- |
| `src/desktop-app/` | C++、Qt、Live2D 渲染、Codex 状态监测和测试 |
| `packaging/` | 从上游保留的打包脚本 |
| `prepare-deepseek-motions.py` | 从本机模型素材生成动作、表情和默认绑定 |
| `start-source-pet.cmd` | 启动本机已部署的桌宠 |
| `SOURCE-BUILD-LOCAL.md` | 本地依赖、构建与运行目录说明 |

## 许可

程序源码沿用仓库中的 PolyForm Noncommercial License 1.0.0。Live2D 模型和美术资源以原作者提供的授权为准。Qt 和 Live2D Cubism SDK/Core 等第三方组件各自遵循其许可。详见 [LICENSE](LICENSE)。
