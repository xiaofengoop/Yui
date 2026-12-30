// Check installed headers, C linkage, platform exports and a frame owned by C++.
#include <yui/mesh.h>
#include <yui/page.h>
#include <yui/touch.h>
#if defined(_WIN32)
#include <yui/win32.h>
#elif defined(__ANDROID__)
#include <yui/android.h>
#endif

int main() {
    static_assert(YUI_ABI_VERSION == 2);
    Yui ui{};
    YuiNode node{};
    YuiSpec button{};
    button.kind = YUI_BUTTON;
    button.id = yui_id(0, "play");
    yui_begin(&ui, &node, 1, {0, 0, 200, 40}, {});
    yui_add(&ui, YUI_ROOT, button);
    if (!yui_end(&ui) || !yui_focus(&ui, button.id)) return 1;
    YuiInput event{};
    event.type = YUI_INPUT_KEY;
#if defined(_WIN32)
    event.key = yui_win32_key(VK_RETURN);
#elif defined(__ANDROID__)
    event.key = yui_android_key(AKEYCODE_ENTER);
#else
    event.key = yui_key("Enter");
#endif
    auto signal = yui_feed(&ui, event);
    return signal.intent == YUI_INVOKE && signal.id == button.id ? 0 : 2;
}
