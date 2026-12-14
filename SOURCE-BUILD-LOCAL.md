# 本机源码构建与模型检查

## 目录与 GitHub

在 `whalemaid` 中维护和提交源码。这个目录已有 Git 历史，当前 `origin` 指向 WhaleMaid 上游。外层 `l2dagent` 用来容纳本机依赖和模型原始包。

| 位置 | 用途 |
| --- | --- |
| `src/desktop-app/`、`packaging/` | 桌宠源码、测试、构建配置和安装脚本，随仓库提交 |
| `start-source-pet.cmd`、`prepare-deepseek-motions.py` | 本机启动入口和动作资源生成脚本，随仓库提交 |
| `build-source/` | 日常 CMake 构建和测试目录 |
| `build-preview/` | 启动脚本使用的运行目录，含可执行文件、DLL、模型、着色器和生成的绑定 |
| `model-source/` | 从原始模型提取的动作与表情，供准备脚本读取 |
| `../build-deps/`、`../DeepSeek免费公皮.zip` | 本机 SDK、工具链和模型原始包 |

`build-preview/Resources/WhaleMaid/` 还存有适配后的模型入口 `WhaleMaid-runtime-v1.model3.json`。当前动作脚本只生成动作、表情及其绑定。清理运行目录前，在本机备份模型入口和完整的 `Resources/WhaleMaid/`。模型与 SDK 按各自许可单独取得。

## 启动与构建

启动前先退出旧的 WhaleMaid 实例，然后双击 `start-source-pet.cmd`。该脚本从 `build-preview` 启动程序，并将本机 MSYS2 和 `build-deps` 的 UCRT64 DLL 目录加入 PATH。

在 `whalemaid` 中打开 PowerShell，使用下面的配置生成 `build-source`。已有 CMake 缓存时，可以直接执行最后一行重新编译。

```powershell
$deps = (Resolve-Path ..\build-deps).Path
$msys2 = 'C:\WORK\msys2'
$env:Path = "$deps\ucrt64\bin;$msys2\ucrt64\bin;$msys2\usr\bin;$env:Path"

cmake -S .\src\desktop-app -B .\build-source -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  "-DCMAKE_CXX_COMPILER=$msys2\ucrt64\bin\c++.exe" `
  "-DCMAKE_PREFIX_PATH=$deps\ucrt64" `
  "-DWHALE_LIVE2D_SDK_ROOT=$deps\CubismSdkForNative-5-r.5" `
  -DWHALE_ENABLE_LIVE2D=ON -DWHALE_BUILD_GUI_TESTS=OFF
cmake --build .\build-source --parallel 4
```

编译完成后，`start-source-pet.cmd` 仍会使用 `build-preview` 内的程序。准备新的运行目录时，需要部署 Qt DLL 和插件、Cubism Core、`FrameworkShaders/` 和完整模型资源。着色器来自 SDK 的 `Framework/src/Rendering/OpenGL/Shaders/Standard/`。将原始 `Animation/` 和 `Exp3/` 放入 `model-source/`，再运行 `python prepare-deepseek-motions.py build-preview` 生成默认绑定。

## Codex 状态与面捕

启动脚本同时配置 Ubuntu 的 Codex 会话目录 `\\wsl.localhost\Ubuntu-22.04\home\max81\.codex\sessions`。桌面端远程打开 WSL 项目和 WSL CLI 都可通过该目录更新状态。发行版、Linux 用户或 Codex 会话目录变动时，可在启动前设置 `WHALEMAID_WSL_SESSIONS` 指向实际的 `sessions` 目录。Windows 会话仍从 `CODEX_HOME` 下查找，默认使用 `%USERPROFILE%\.codex`。

右键桌宠可切换“VTube Studio 面捕”。在 VTube Studio 启用本地插件 API 和摄像头或手机追踪，并在首次连接时允许插件。连接使用本机 8001 端口。未检测到脸、连接断开或关闭面捕时，桌宠恢复鼠标追踪。授权令牌保存在当前进程内，重启后重新授权。面捕控制头部、眼睛和嘴部，脸部角度经平滑后还驱动 PositionX/Y/Z 身体物理输入。Codex 状态手势和表情仍可使用。Qt WebSockets 位于 `build-deps/ucrt64`。

## 动作、表情与渲染

修复在 `src/desktop-app/src/live2d/MaskBufferSizing.hpp` 和 `PetCubismModel.cpp`：根据模型实际使用的不同遮罩组数量分配缓冲区。DeepSeek 模型检测到 49 组，需要 2 个缓冲区；单缓冲区的 SDK 布局仅支持 36 组。测试 `WhaleMaidMaskBufferTests` 覆盖边界和重复组。

待机包含呼吸、眨眼、左右转头和轻微身体摆动。鼠标追踪通过模型的 `AngleX/Y/Z` 和 `PositionX` 输入控制头部与身体，眼球同时追踪；这些输入会经过物理系统产生对应的输出参数。待机参数同样写入物理输入，避免被物理计算覆盖。鼠标位置按桌面范围归一化，追踪由 SDK 平滑。模型自带的 IDLE 动画主要控制哭泣、特效和面部切换，并非自然呼吸或摇头，因此没有作为循环待机使用。思考和等待批准使用抬手，工作使用竖手指。状态绑定位于 `build-preview/Resources/WhaleMaid/motion-bindings.json`，进出动作来自原模型的手势动画。`prepare-deepseek-motions.py` 生成动作副本时移除了涉及整体外观的 Param56 和 Param57 曲线，并将循环关闭。切换手势前会先播放当前手势的收回动作。

表情绑定由 `build-preview/Resources/WhaleMaid/expression-bindings.json` 配置：思考使用圈圈眼和加载，工作使用爱心眼、前倾和脸红。`StateExpressions.hpp` 使用 Live2D 官方表情对象叠加多个 exp3，每帧从基础参数出发，避免累积；切换时先淡出旧表情再淡入新表情。等待批准及待机默认没有表情。可运行 `DeepSeekMotionTests.exe` 并传入模型资源目录，验证表情切换、动作、头部追踪以及呼吸对模型顶点的影响。

面捕睁眼使用模型原始映射：输入 0～0.8 映射到眼部参数 0～1.5。

面捕关闭时，鼠标静止 5 秒后会随机看向不同方向，每次停留约 2.5～4.5 秒；鼠标移动后恢复追踪。

任务状态及回复动画期间停止随机张望并恢复看鼠标。检测到一条 agent_message 记录后播放约 2.2 秒模拟口型，不读取回复文字；这不代表逐字流式输出，面捕启用时嘴部由面捕控制。

工作状态持续播放模拟口型，收到回复事件也会短暂播放；面捕有效时由面捕控制嘴部。

右键桌宠选择“状态表情设置”，可为待机、思考、工作和等待批准各自多选表情。保存后立即重新载入；配置按模型名保存在本机状态目录的 `models/<模型名>/expression-bindings.json`，覆盖模型随附默认值，不会因重新构建丢失。表情列表扫描模型的 Exp3 目录；准备脚本会复制全部原始 exp3 文件。

编辑时切换状态或勾选表情会实时预览；预览不改变保存的绑定，取消或关闭后恢复最新任务状态的表情，保存则应用新绑定。

渲染申请 4 倍多重采样，并将 Live2D 遮罩图集从默认 256 提高到 1024（受显卡纹理尺寸限制），以改善遮罩边缘；实际多重采样可用性由图形驱动决定。
