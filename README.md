# Yui · 越界

一个可嵌入现有应用和游戏的 C17 UI 框架。宿主保留窗口、事件循环、字体和图形设备，Yui 处理控件状态、布局、命中、输入与绘制命令。可以只用其中一个模块。

**[v0.1.0-alpha.1 测试版](https://github.com/xiaofengoop/Yui/releases/tag/v0.1.0-alpha.1)** · [接入指南](docs/host.md) · [选择器](docs/choices.md) · [开发规范](CONTRIBUTING.md) · [MIT](LICENSE)

![选择器展开后的控件状态与操作记录](docs/controls.png)

下载 [Yui-Controls.html](https://github.com/xiaofengoop/Yui/releases/download/v0.1.0-alpha.1/Yui-Controls.html) 后用浏览器离线打开。可以搜索、键盘选取、切换主题、保存画布和重放事件。「外部画布」展示在同一场景中如何把点击分配给下拉菜单和纸飞机。示例中的模型名称是本地测试数据。

## 接入项目

使用 CMake 3.25+ 和支持 C17 的编译器。将指定版本放在自己工程的 `external/Yui` 下。

```sh
git clone --depth 1 --branch v0.1.0-alpha.1 https://github.com/xiaofengoop/Yui.git external/Yui
```

在已有目标 `my_app` 后添加以下配置。父工程需要启用 C 语言，C++ 可以直接包含公开头文件。

```cmake
add_subdirectory(external/Yui)
target_link_libraries(my_app PRIVATE Yui::yui)
```

使用预编译包时，将 `CMAKE_PREFIX_PATH` 指向解压后的 `targets/<目标>`，用 `find_package(Yui CONFIG REQUIRED)` 代替 `add_subdirectory`。需要操作系统输入适配时再链接 `Yui::win32` 或 `Yui::android`。核心库没有第三方运行时依赖。

| 目标目录 | 预编译条件 |
| --- | --- |
| `windows-x64` | MSVC x64 Release，动态 CRT /MD，含 Win32 输入 |
| `android-arm64-v8a`、`android-x86_64` | Android API 34，NDK r28，含原生输入 |
| `linux-x86_64-musl` | x86-64 musl，窗口与绘图由宿主提供 |
| `wasm32-wasi` | WASI Preview 1，窗口与绘图由宿主提供 |

独立发布版本从 0.1.0-alpha.1 开始，沿用 `YUI_ABI_VERSION = 2`。测试期间建议固定 Git 标签或提交。使用同一包里的头文件和静态库，更换目标架构、CRT 或版本时重新构建。CMake 的 0.1.0 只表示数字版本，具体测试版以标签为准。

## 从源码验证

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix out
```

- [最小 C 宿主](examples/panel.c) 演示建树、点击、更新复选框并验证下一帧的绘制命令。示例使用控制台输出，无需创建窗口。
- [C++17 宿主](tests/consumer) 演示同一份代码以源码或安装包接入。
- [离线交互示例](examples/controls) 可用 Node.js 22 和 Zig 0.14.1 运行 `node examples/controls/build.mjs` 生成 `build/controls/Yui-Controls.html`。这两个工具只用于示例。
- 独立构建时用 `-DBUILD_TESTING=OFF` 跳过测试。作为子目录时默认不开测试，父项目可启用 `YUI_BUILD_TESTS` 和 `enable_testing()`。

## 按需使用

| 需求 | 入口 |
| --- | --- |
| 只要筛选、键盘导航和选项提交 | [choice.h](include/yui/choice.h)，只编译 `widgets/choice.c` 即可 |
| 自有原生控件，复用页面和动作 | [page.h](include/yui/page.h)、[behavior.h](include/yui/behavior.h) |
| 控件树、滚动、模态层、输入、诊断 | [ui.h](include/yui/ui.h)、[edit.h](include/yui/edit.h) |
| 自有绘制后端或 GPU 管线 | [paint.h](include/yui/paint.h)、[mesh.h](include/yui/mesh.h) |
| 自定义主题 | [theme.h](include/yui/theme.h)，复制默认主题并通过 `YuiRenderer.theme` 传入 |

试用时如遇问题，请附上版本、平台、编译器、视口与缩放、最小操作顺序和期望结果。请删去真实输入、密钥和私有项目内容。
