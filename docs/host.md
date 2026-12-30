# 接入现有窗口或场景

## 一次交互的顺序

1. 每个独立界面拥有一份初始清零的 `Yui`，所有操作由宿主串行执行。每次重建都调用 `yui_begin`、`yui_add`、`yui_end`。根节点使用 `YUI_ROOT`，其他节点传父节点的数组下标。给每个控件分配不随排序变化的非零 ID。若复用 ID 表示新数据，增加 `revision`。
2. 节点数组、主题、编辑器、滚动位置、文字、选项和回调上下文由宿主保管，至少保留到下次 `yui_begin`。检查 `yui_end`，容量不足、重复 ID 或非法层级会使本次构建失败。即使某个 `yui_add` 失败也要结束构建。
3. 把窗口坐标换算到逻辑视口，交给 `yui_feed`。只有 `handled == false` 的事件可以继续交给场景。按 `intent`、`id`、`value` 更新业务数据。几何、可见性、选项或目标发生变化时，先重建再处理下一次命中。
4. 捕获期间即使指针移出区域，也要交付匹配的移动和抬起。捕获丢失传 `YUI_INPUT_LOST`，窗口失焦传 `YUI_INPUT_BLUR`。多点触摸可用 `yui_touch`。开始异步粘贴或输入法请求时记录 `yui_editor_token` 的非零值，回调时填入事件的 `editor`。过期的提交会被消费并丢弃。
5. 需要绘制时调用 `yui_paint`。回调同步运行，禁止在回调中重建同一棵树。异步渲染要复制指令和文字。对 `YuiDraw.text_bytes > 0` 的文字只读给定字节数，其余文字以 NUL 结尾。提供匹配的字体测量、字形回退和栅格化。没有测量回调时只估算宽度。
6. 用 `yui_inspect` 读取无正文的控件快照。复现交互时还要保存视口、字号、事件顺序、修订号和必要的模型状态。敏感输入使用合成数据。

## 可选网格

将 `yui_mesh_begin` 返回的渲染器传入 `yui_begin`。为文字和图像提供 `YuiResolve`，为文本提供 `YuiMeasure`。先完成布局和绘制，再检查 `mesh.failed`。失败时丢弃整帧网格，按需要扩大宿主缓冲区或修正纹理解析。16 位索引对应每次生成最多 65536 个顶点。

依次提交 `YuiBatch`。`first` 和 `count` 的单位是索引，三角形采用左上角逻辑原点、直通 RGBA 和非预乘透明度。纹理 0 表示纯色。关闭背面剔除，用 `yui_scissor(batch.clip, mesh.viewport, pixels, bottom_left)` 取得像素裁剪框，跳过空范围。OpenGL 左下原点传 true，左上原点传 false。使用结束后恢复宿主图形状态，最后释放不再引用的纹理。

## 平台输入

- Windows 可选 `Yui::win32`。将实际 HWND、窗口 DPI 和物理偏移交给 `YuiWin32`，Unicode 窗口过程调用 `yui_win32_message`，光标位置变化后用 `yui_win32_ime` 同步候选窗。宿主保留消息循环和图形设备。
- Android NDK 可选 `Yui::android`。通过 `YuiAndroid` 提供像素密度和偏移，交付 `AInputEvent` 后由宿主结束输入队列事件。同步输入用 `yui_android_text`，传标准 UTF-8，分开传预编辑和提交，失焦用 `yui_android_blur`。
- 浏览器示例使用独立 WebAssembly 模块，宿主通过 Canvas 绘制。WASI 库适合提供对应运行环境的工程。两种目标的导入条件不同。
- 已有原生视图时，`yui_page_visit` 可以投影页面条目，`yui_dispatch` 处理离散事件。原生编辑器继续处理连续选区、输入法和无障碍。

## 已知边界

内建编辑器按 UTF-8 码点定位，不保证完整字素簇、双向文字和复杂排版。节点上限是容量保护，ID 查找使用线性扫描，大列表宜只挂载可见区域并做性能实测。不要在多个线程同时修改同一上下文。
