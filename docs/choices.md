# 选择器接入

```c
#include <stddef.h>
#include <yui/choice.h>

static const YuiItem items[] = {
    {.id = "", .title = "跟随默认"},
    {.id = "expedited", .title = "Fast", .alias = "Fast"}
};

const char *accept_next(void) {
    YuiChoice menu = {0};
    int map[3];
    YuiFilter filter = {.value = "", .query = ""};
    if (!yui_choice_filter(&menu, items, 2, filter, map, 3)) return NULL;
    yui_choice_page(&menu, 2);
    yui_choice_event(&menu, (YuiEvent){.action = YUI_DOWN});
    YuiResult result = yui_choice_event(&menu, (YuiEvent){.action = YUI_ENTER});
    return result == YUI_COMMIT ? items[map[menu.cursor]].id : NULL;
}
```

上面的函数返回 `expedited`。真实界面中，每个选择器单独保存一个 `YuiChoice` 和容量至少为条目数加一的 `map`。宿主把已提交的值和编辑前快照留在表单中，关闭时即可丢弃临时状态。

1. 用 [choice.h](../include/yui/choice.h) 投影候选。文本采用 UTF-8，英文 ASCII 检索忽略大小写，其他文字按原文匹配子串。显示名和 ID 可以不同。空 ID 是有效的默认项。编辑模式下，未匹配的输入映射为 `YUI_CUSTOM`，不能拿它当数组下标。只有可信的无歧义别名才填入 `alias`。
2. 重新过滤或刷新目录会递增 `revision`，并清除按压。延迟事件携带产生它的修订号。回车和点选只在收到 `YUI_COMMIT` 时读取当前投影。撤销时恢复整个表单快照。Tab 退出弹层并交还宿主处理焦点。系统输入法组字期间由系统处理按键。
3. [paint.h](../include/yui/paint.h) 根据视口、输入框、字段标题和需避开的按钮计算可用区域。调用 `yui_choice_page` 同步行数。布局坐标在同一个空间内，原点可为负。默认绘制用逻辑像素，宿主统一换算 DPI。重排后应取消进行中的指针捕获。
4. 输入事件通过同一个 `yui_choice_event` 处理。没有原生列表时，[pointer.h](../include/yui/pointer.h) 提供坐标到事件的转换，支持拖动、滚轮和点外关闭。每条指针流独立保存手势，宿主负责转发捕获丢失事件。只把 `YUI_PASS` 交给底层场景。
5. 渲染时传入 `YuiPainter`。默认主题可用 `yui_default_palette()` 复制并修改。绘制回调同步执行，不能长期持有文本指针。默认颜色为 `0xRRGGBB`。宿主处理字体回退、裁剪、缩放和文本溢出。使用系统列表时，可直接消费状态并由平台提供文本输入、滚动和无障碍语义。
