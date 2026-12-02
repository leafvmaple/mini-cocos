# zocos

**zocos** 是为学习 [cocos2d-x](https://github.com/cocos2d/cocos2d-x) 而**自研**的极简 2D 引擎示例：用 GLFW + OpenGL 3.3 Core / Vulkan 1.0 实现与 cocos2d-x 相近的概念（`Director`、`Scene`、`Node`、`Sprite`），便于对照官方引擎理解场景图、变换与渲染循环。仅供学习阅读，不面向生产。

命名与约定见仓库根目录 [`CONVENTIONS.md`](CONVENTIONS.md)（供人类与 AI 助手统一遵循）。

## Features

- GLFW 窗口与可切换的 **OpenGL 3.3 Core / Vulkan 1.0 / CPU SOFTWARE** 渲染后端
- 正交 2D 投影（Y 轴向上，帧缓冲左下角为原点）
- 场景图：父子节点、局部变换（位置、缩放、旋转、锚点、内容尺寸）
- 带纹理的四边形；可选 PNG/JPEG 等（[stb_image](https://github.com/nothings/stb)，`third_party/stb_image.h`）
- 文本渲染：`Label` 使用 TTF/OTF 字体（`stb_truetype`）动态栅格化；仓库内置免费 Noto 字体（`fonts/`）
- 资源缓存：`TextureCache` 复用纹理并按引用计数自动释放 GPU 资源
- 帧动画：`Animation` + `Animate`（可通过 `setTextureRect` 切换图集帧）
- 缓动动作：`ActionEase` 包裹任意 `ActionInterval`，内置 `EaseSine*` / `EaseCubic*`（In/Out/InOut）曲线，以及带 `rate` 指数的乘幂缓动 `EaseIn` / `EaseOut` / `EaseInOut`
- 输入事件：键盘、鼠标与单点 Touch；Touch 支持认领、吞噬和场景图优先级，桌面左键拖动会映射为完整触摸序列
- Lua 脚本导出系统（`cc.*`）：可在 Lua 中创建 `Director` / `Scene` / `Sprite` / `Label` 并驱动 `Action`
- 场景管理：`Director` 支持 `replaceScene` 淡入淡出，以及可暂停/恢复 Action 和 Scheduler 的 `pushScene` / `popScene` 场景栈
- 示例：Lua 脚本中的精灵轨道运动与自转（或通过命令行传入图片路径）

## Requirements

- **CMake** 3.16+
- **C++17** 编译器
- 当前宿主文件服务与 SOFTWARE 窗口显示实现使用 Windows；无窗口核心与软件库不依赖 Win32
- GPU 宿主需要对应的 OpenGL/Vulkan 驱动；SOFTWARE 使用 GLFW 无 API 窗口 + GDI，不需要 GPU API
- 宿主首次配置会获取 GLFW；只有启用脚本目标时才获取 Lua。无窗口、无 Lua 配置不获取这些依赖
- Vulkan SDK 可选；找不到 SDK 时，CMake 会自动拉取 Vulkan Loader 与 Headers

## Build

渲染后端在配置时通过 `ZOCOS_RENDER_API` 选择。建议为不同后端使用独立构建目录，避免在同一目录中切换缓存；当前默认后端是 Vulkan。

```bash
# OpenGL 3.3（依赖少，适合先阅读渲染流程）
cmake -S . -B build-opengl -DZOCOS_RENDER_API=OPENGL
cmake --build build-opengl --config Release

# Vulkan 1.0（未安装 Vulkan SDK 时会自动拉取编译依赖）
cmake -S . -B build-vulkan -DZOCOS_RENDER_API=VULKAN
cmake --build build-vulkan --config Release
```

在 Windows（Visual Studio 生成器）下，可执行文件一般在：

`build-opengl/Release/zocos.exe` 或 `build-vulkan/Release/zocos.exe`。使用 Ninja 等单配置生成器时，可执行文件直接位于对应构建目录下。

其他系统当前可配置无窗口库与测试；宿主文件服务和窗口显示端尚需平台实现。

### 软件渲染与无窗口构建

```bash
# 独立引擎库、CPU 后端和测试：不配置 GLFW、GPU SDK、Lua 或 Win32 文件实现
cmake -S . -B build-headless -DZOCOS_BUILD_HOST=OFF -DZOCOS_BUILD_LUA=OFF -DZSTL_DIR=../zstl/include
cmake --build build-headless --config Debug
ctest --test-dir build-headless -C Debug --output-on-failure

# Windows CPU 窗口演示，复用真实 Sprite / Label / Button / Director
cmake -S . -B build-software -DZOCOS_RENDER_API=SOFTWARE -DZOCOS_BUILD_LUA=OFF
cmake --build build-software --config Release
./build-software/Release/zocos_demo.exe
./build-software/Release/zocos_demo.exe --self-test --snapshot scene.ppm
```

不限帧运行会保持窗口；Escape 关闭。按钮暂停/恢复棋盘精灵旋转，叠加纹理展示透明混合。
`--frames N` 是主动退出的冒烟测试；`--self-test` 默认运行 60 帧，通过引擎事件验证两次按钮切换，
不向桌面注入输入。`--snapshot` 保存软件内存缓冲的 PPM，适合检查像素，**不是窗口截图**。
字体从可执行文件旁的 `fonts/` 查找，因此演示可以从其他工作目录启动。
把 `ZOCOS_RENDER_API` 改为 OPENGL 或 VULKAN 后，`zocos_demo` 使用完全相同的场景；
原有 Lua 程序目标仍名为 `zocos`，默认启用 `ZOCOS_BUILD_LUA`。

| 目标 | 内容与依赖 |
| --- | --- |
| `zocos_core` | Director、场景、动作、事件、UI、资源缓存及通用 FileUtils；无窗口/GPU/Lua 实现 |
| `zocos_software` | SoftwareRenderDevice；仅依赖引擎头和选定的 STL |
| `zocos_platform` | 选定的 GLFW View、平台工厂与渲染/显示实现；仅 HOST 开启时存在 |
| `zocos_files_win32` | Win32 FileUtils 单例与文件实现；仅 HOST 开启时存在 |
| `zocos_scripting` | Lua 封装与 Lua 库；仅 LUA 开启时存在 |

嵌入应用链接 `zocos_core` 与 `zocos_software`，由平台提供现有 `createDefaultView`、
`createDefaultRenderDevice` 与 `FileUtils::getInstance` 服务。静态核心库本身不绑定文件单例。
现有无窗口测试用平台/缓存 stub 隔离文件访问，并链接真实核心库与软件库。
目标通过 `zocos_config` 公开 C++17、include 路径和 STL 配置；外部工程不必重复设置。

`SoftwareRenderDevice` 默认拥有输出内存，`getOutputBuffer()` 在有效帧后返回 `PixelBuffer`：
RGBA8 字节顺序、左上角地址、向下的行、宽高、字节行跨度和可访问长度。
`setOutputBuffer()` 可绑定调用方所有的缓冲，校验长度与跨度；行末 padding 不写入。
调用方必须保持地址有效直至重新绑定、`useOwnedOutputBuffer()` 或设备销毁；尺寸不匹配的帧跳过。
设备拥有的地址在 resize、重新绑定或销毁后失效。`PixelBufferPresenter` 同步借用该缓冲，
需要跨帧保留时必须复制。Windows Presenter 只负责 RGBA→BGRA 转换与 GDI 显示，CPU 绘制与显示分离。
`SoftwareRenderDevice` 和拥有 GLFW 窗口的 `SoftwareViewImpl` 均不可拷贝或移动，
避免复制内部缓冲绑定、重复销毁窗口或使回调保存的对象地址失效；可移动持有它们的 `unique_ptr`。

软件后端支持 RGBA8/A8、最近邻及 clamp-to-edge、顶点颜色、命令透明度、二维仿射投影/变换、
三角形 viewport 裁剪、固定子像素 top-left 共享边缘规则。退化、非有限及不完整三角形跳过。
透视投影暂不支持。缓冲/纹理尺寸限制为 1..32768，保障边缘整数运算不溢出。
纹理上传立即复制；源内存需覆盖全部行，负 stride 不支持。UV 的 v=0 指向纹理底部；
上传 origin 可选，局部更新目标坐标始终为 TopLeft。删除后的句柄不复用；非法更新不修改资源。
混合 RGB 为 `srcRGB * srcAlpha + dstRGB * (1-srcAlpha)`，目标 alpha 为 source-over（与 Vulkan 一致）。
GL 目前对目标 alpha 使用 SRC_ALPHA；在透明目标上 alpha 数值会不同。GPU 后端使用线性采样，
所以软件与 GPU 的字形边缘和缩放纹理不保证逐像素相同。

### Freestanding 编译（zstl）

引擎通过 `mstd` 别名（`src/base/ZCStd.h`）选择库：普通构建使用 `std`，
`ZOCOS_FREESTANDING=ON` 使用 `sys`。zstl 本身始终是 freestanding 库，
不依赖宿主 STL 头文件，也没有宿主模式开关。普通构建不要求 zstl 存在。

先用 `git submodule update --init --recursive` 取得 zstl。
`ZSTL_DIR` 接受 checkout 或直接包含 `sys/` 的 include root。
使用目标平台工具链关闭 HOST/LUA/TESTS 后，可编译核心和软件渲染静态库：

```bash
cmake -S . -B build-freestanding -DCMAKE_TOOLCHAIN_FILE=/path/to/toolchain.cmake \
  -DZOCOS_FREESTANDING=ON -DZOCOS_BUILD_HOST=OFF \
  -DZOCOS_USE_CRT=OFF -DZOCOS_BUILD_LUA=OFF -DZOCOS_BUILD_TESTS=OFF
cmake --build build-freestanding --target zocos_core zocos_software
```

`ZOCOS_USE_CRT` 独立控制 C runtime 接入。Windows 可使用 zstl 配合现有 CRT
启动软件渲染示例，整个引擎使用 `sys`，不需要 C++ STL 头文件或 MSVC STL DLL：

```powershell
cmake -S . -B build-software-zstl -DZOCOS_FREESTANDING=ON -DZOCOS_USE_CRT=ON `
  -DZOCOS_RENDER_API=SOFTWARE -DZOCOS_BUILD_HOST=ON `
  -DZOCOS_BUILD_LUA=OFF -DZOCOS_BUILD_TESTS=OFF
cmake --build build-software-zstl --config Release --target zocos_demo
.\build-software-zstl\Release\zocos_demo.exe
```

C runtime 的声明接入和 C++ 分配 ABI 实现在引擎平台层；zstl 自身不引入系统头。
Windows 文件服务在 zstl 配置下使用 Win32 API，普通 STL 配置继续使用原有实现。

STB 的接口适配集中在平台头 `ZCStbImage.h` 和 `ZCStbTruetype.h`；其基础 C 类型头由编译器提供，
不通过 zstl 提供同名标准头。分配、内存拷贝、数学、输出、静态析构和 RTTI
符号由最终平台运行时提供，完整核心中的 Animate 使用 `dynamic_cast<Sprite*>`。
`ZOCOS_RUNTIME_HEADER` 可用于额外的平台声明；`ZOCOS_USE_CRT=OFF` 配置下，
静态库编译成功不表示平台可执行文件已链接运行。

### clangd（Cursor / VS Code）

仓库已包含 **`.clangd`** 与 **`.vscode/settings.json`** 中的 clangd 选项：优先使用仓库根目录的 **`compile_commands.json`**（与真实编译参数一致，含 FetchContent 的 GLFW 头路径）。

1. 安装扩展：**Clangd**（`llvm-vs-code-extensions.vscode-clangd`），若用 CMake 配置工程可再装 **CMake Tools**（见 `.vscode/extensions.json` 推荐列表）。
2. 生成 clangd 专用编译数据库（推荐，**不影响你现有 build 目录**）：

   ```bash
   .\gen_compile_commands.bat
   ```

   该脚本会在 `build-clangd/` 下执行 CMake（Ninja）并把 `compile_commands.json` 复制到仓库根目录，供 clangd 索引。若系统 `PATH` 里没有 Ninja，会自动尝试使用 Visual Studio 自带 Ninja；若当前终端缺少 `cl.exe` 环境，也会自动尝试初始化 VS 构建环境。

3. 也可手动配置并生成编译数据库（**Ninja** 在 Windows 上会生成 `compile_commands.json`，利于 clangd）：

   ```bash
   cmake -S . -B build-clangd -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
   cmake --build build-clangd
   ```

4. 若使用 **CMake Tools**，已设置 `cmake.copyCompileCommands`，配置成功后会将 `compile_commands.json` 复制到仓库根目录，便于工具查找。
5. 纯 **Visual Studio 生成器** 在部分 CMake 版本下可能不产生 `compile_commands.json`，此时 clangd 会回退到项目根目录的 **`.clangd`**（仅含 `-Isrc` 等；GLFW 路径可能不全）。需要完整索引时请改用 **Ninja** 或升级 CMake。

> 为什么之前“加了 json 后反而编译不过”？
>
> 常见原因不是 json 本身，而是把 clangd 配置“强写”进真实构建链，例如：
>
> - 强制 `CMAKE_C_COMPILER` / `CMAKE_CXX_COMPILER` 改为 clang（破坏原有 MSVC 工具链）
> - 把 clangd 专用参数写进全局 `target_compile_options`
> - 复用同一个 `build/` 目录切换生成器（Visual Studio 和 Ninja 混用）
>
> 本仓库现在采用“clangd 专用 build 目录 + 根目录 compile_commands.json”的方式，避免影响正常编译。

### clang-format

根目录 **`.clang-format`** 约定 **4 空格**缩进（基于 LLVM，列宽 100）。**`.clang-format-ignore`** 排除 `third_party/`。工作区已开启 **`editor.formatOnSave`**，保存时由 **Clangd** 按 `.clang-format` 格式化 C/C++。

在终端批量格式化（需已安装 LLVM，且 `clang-format` 在 `PATH` 中）：

```bash
# 示例：仅格式化 src（PowerShell）
Get-ChildItem -Path src -Recurse -Include *.cpp,*.h | ForEach-Object { clang-format -i $_.FullName }
```

## Run

```bash
# 内置棋盘格纹理
./build-opengl/Release/zocos.exe   # Windows + Visual Studio 生成器示例
./build-opengl/zocos               # Ninja / Linux / macOS 示例

# 图片（stb_image 支持的常见格式）
./build-opengl/zocos path/to/image.png
```

默认会执行 `scripts/main.lua`，CMake 在构建后会自动把 `scripts/` 目录复制到可执行文件同级目录。

## Tests

仓库带有一组**无窗口/无 GPU 依赖**的单元测试（`tests/`），覆盖数学（`Mat4`/正交投影/节点局部矩阵）、UTF-8 解码、`Ref` 引用计数与 autorelease 池，以及 `Renderer` 的排序/合批逻辑（用 fake device 验证同纹理合并、精灵合批、同 key 交错纹理保序）。测试目标 `zocos_tests` 只编译自包含的引擎源文件，不拉入 GL/Vulkan/窗口代码。

```bash
cmake -B build-headless -DZOCOS_BUILD_HOST=OFF -DZOCOS_BUILD_LUA=OFF
cmake --build build-headless --config Debug --target zocos_tests
ctest --test-dir build-headless -C Debug --output-on-failure
```

测试默认开启，可用 `-DZOCOS_BUILD_TESTS=OFF` 关闭。新增像素测试覆盖哨兵/边界裁剪、alpha、
纹理方向与非紧密跨度、共享边缘、RGBA/A8 局部更新、复制/销毁生命周期、UV clamp、变换/合批及 presenter。
freestanding 配置关闭这些依赖宿主 STL 的测试。CI 覆盖 SOFTWARE、OPENGL、VULKAN，
普通 STL 的无窗口测试，以及使用 zstl、无 CRT 的 freestanding 静态库编译。

## Project layout（对齐 cocos2d-x 模块划分）

| Path | Role |
| ------ | ------ |
| `src/math/ZCMath.h` | `Vec2`、`Size`、`Mat4`（文件名避免与系统 `Math.h` 在大小写不敏感盘上冲突） |
| `src/base/ZCDirector.*` | 主循环、GL 上下文、投影、当前场景（类型为 `Director`） |
| `src/base/ZCTextureCache.*` | 纹理资源缓存与 GPU 纹理生命周期管理（类型为 `TextureCache`） |
| `src/2d/ZCNode.*` | 场景图基类：`visit`、`updateTree`、变换（类型为 `Node` / `Scene`） |
| `src/2d/ZCSprite.*` | 纹理四边形与简单着色器（类型为 `Sprite`） |
| `src/base/ZCAction.*` | 基础动作系统（含 `Animation` / `Animate` 帧动画） |
| `src/scripting/ZCLuaEngine.*` / `src/scripting/ZCLuaManual.*` | Lua 引擎封装、统一导出入口（`register_all_zocos*`）与手动导出 |
| `src/platform/opengl/` | OpenGL 3.3 View、最小函数入口与 RenderDevice |
| `src/platform/vulkan/` | Vulkan View、交换链、资源与 RenderDevice |
| `src/platform/software/` | CPU 软件 RenderDevice、借用/自有 PixelBuffer 与独立宿主显示端 |
| `examples/software_demo.cpp` | CPU/GPU 共用场景与按钮/像素自测 |
| `src/main.cpp` | 引擎入口（加载并执行 Lua demo 脚本） |
| `scripts/main.lua` | Lua demo 场景脚本 |
| `.clang-format` / `.clang-format-ignore` | 代码风格（4 空格）；忽略第三方目录 |
| `third_party/stb_image.h` | 纹理加载 |
| `CONVENTIONS.md` | 项目命名与设计约定 |

头文件以 **`src` 为 include 根**，写法类似 cocos：`#include "math/ZCMath.h"`、`#include "2d/ZCNode.h"` 等。

## 设计备忘与后续优化方向

### `AutoreleasePool` / `PoolManager` 内存管理替换（待评估）

当前 `Ref::autorelease()` + `AutoreleasePool` + `PoolManager`（`src/base/ZCAutoreleasePool.*`）是对齐 cocos2d-x（源自 Objective-C `NSAutoreleasePool`）的经典设计，便于对照学习 cocos2d-x 的引用计数与栈式作用域释放机制。

但在现代 C++17 引擎中，这套设计存在以下局限：

- 依赖全局单例 `PoolManager`，天然非线程安全；
- 工厂函数（`create()`）返回裸指针并隐式寄存到当前池，容易出现忘记 `retain()` 导致下一帧野指针的隐蔽问题；
- 引擎实际主路径主要只在 `Director::mainLoop()` 使用每帧池，栈式嵌套局部池在常规场景下利用率较低。

**后续若向现代 C++ 演进，可考虑替换方案**：

1. **所有权显式化**：为 `Ref` 引入轻量侵入式智能指针（如 `RefPtr<T>`，兼容 freestanding / `zstl`），或对非共享对象改用 `mstd::unique_ptr<T>`，让 `create()` 直接返回智能指针，移除 `autorelease()` 与全局 `PoolManager`。
2. **按需延迟销毁**：对于“遍历中安全移除节点”等确实需要延后释放的场景，可改为显式延迟销毁队列（类似 Godot 的 `queue_free()`），避免所有临时对象默认走帧末释放池。
3. **Lua 绑定同步调整**：`src/scripting/ZCLuaManual.cpp` 中 userdata 生命周期直接与 `RefPtr<T>` 或显式 `retain`/`release` 绑定，不再依赖主循环的 `framePool`。

### 2D 渲染分层与演进路线

当前 2D 渲染已通过用户自定义编号的 `RenderLayer`（`uint16_t`，默认 `0`，升序绘制、不跨 Layer 合批）+ 有符号 `globalZOrder`（经 `encodeGlobalZOrder` 映射到 16 位）接入 `makeRenderSortKey(layer, globalZOrder, 0)`，并保持同层提交顺序与事件命中顺序一致；三个后端均已原生支持 2D 画家算法下的任意层叠半透明混合。应用方可以按自身场景自由定义 layer 语义（例如游戏的世界/HUD/调试层，或 UI 框架的桌面/窗口/弹窗/光标层）。

针对 2D UI 场景（尤其是 CPU 软光栅 `SoftwareRenderDevice`），**不建议**照搬 3D 引擎的“Z-Buffer + Opaque/Transparent 双 Pass”（UI 元素普遍含抗锯齿/圆角/字形 Alpha，且全屏深度缓冲会增加软件渲染带宽开销）。后续演进优先按以下顺序推进：

1. **裁剪矩形（Scissor / Clip Rect）**：支持容器与滚动区域裁剪；
2. **脏矩形重绘（Dirty Rect / Damage Tracking）**：仅重绘帧间发生变化的屏幕区域；
3. **逐命令不透明快路径**：在 `SoftwareRenderDevice` 对纯不透明命令跳过 Alpha 混合直接覆盖写入；
4. **2D 矩形遮挡剔除**：在 CPU 侧裁掉被上层完全不透明区域遮盖的底层区域。

## License

本仓库中的引擎示例代码可自由用于学习、修改。

`stb_image.h` 遵循其文件头中的许可说明。
