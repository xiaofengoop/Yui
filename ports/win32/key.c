#include "yui/win32.h"

YuiKey yui_win32_key(WPARAM key) {
    switch (key) {
    case VK_TAB:
        return YUI_KEY_TAB;
    case VK_ESCAPE:
        return YUI_KEY_ESCAPE;
    case VK_RETURN:
        return YUI_KEY_ENTER;
    case VK_SPACE:
        return YUI_KEY_SPACE;
    case VK_LEFT:
        return YUI_KEY_LEFT;
    case VK_RIGHT:
        return YUI_KEY_RIGHT;
    case VK_UP:
        return YUI_KEY_UP;
    case VK_DOWN:
        return YUI_KEY_DOWN;
    case VK_HOME:
        return YUI_KEY_HOME;
    case VK_END:
        return YUI_KEY_END;
    case VK_PRIOR:
        return YUI_KEY_PAGE_UP;
    case VK_NEXT:
        return YUI_KEY_PAGE_DOWN;
    case VK_BACK:
        return YUI_KEY_BACKSPACE;
    case VK_DELETE:
        return YUI_KEY_DELETE;
    case 'A':
        return YUI_KEY_A;
    case 'C':
        return YUI_KEY_C;
    case 'X':
        return YUI_KEY_X;
    case 'V':
        return YUI_KEY_V;
    default:
        return YUI_KEY_NONE;
    }
}
