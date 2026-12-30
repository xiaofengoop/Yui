#include "yui/win32.h"
#include <windowsx.h>
#include <imm.h>
#include <stdlib.h>
#include <string.h>

static YuiSignal consumed(bool owned) {
    return (YuiSignal){.handled = owned, .intent = owned ? YUI_HANDLED : YUI_NATIVE};
}
static unsigned modifiers(YuiWin32 *p, LPARAM l) {
    unsigned mod = 0;
    if (GetKeyState(VK_CONTROL) < 0) mod |= YUI_CONTROL;
    if (GetKeyState(VK_MENU) < 0) mod |= YUI_ALT;
    if (GetKeyState(VK_SHIFT) < 0) mod |= YUI_SHIFT;
    if (l & (1L << 30)) mod |= YUI_REPEAT;
    if (p->composing) mod |= YUI_COMPOSING;
    return mod;
}
static int scale(YuiWin32 *p) {
    return p->dpi && p->dpi <= 9600 ? (int)p->dpi : 96;
}
static int logical(int physical, int dpi) {
    int64_t v = (int64_t)physical * 96;
    return (int)((v < 0 ? v - dpi + 1 : v) / dpi);
}
static void release(YuiWin32 *p) {
    bool mine = p->captured;
    p->captured = false;
    if (mine && GetCapture() == p->window) ReleaseCapture();
}
static YuiSignal pointer(YuiWin32 *p, UINT msg, WPARAM w, LPARAM l) {
    POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
    YuiInput e = {0};
    if (msg == WM_MOUSEWHEEL) {
        ScreenToClient(p->window, &pt);
        e.type = YUI_INPUT_WHEEL;
        e.delta = -MulDiv(GET_WHEEL_DELTA_WPARAM(w), 48, WHEEL_DELTA);
    } else if (msg == WM_MOUSEMOVE) {
        e.type = YUI_INPUT_MOVE;
        if (!p->tracking) {
            TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, p->window, 0};
            p->tracking = TrackMouseEvent(&t) != 0;
        }
    } else if (msg == WM_LBUTTONUP)
        e.type = YUI_INPUT_UP;
    else
        e.type = YUI_INPUT_DOWN;
    e.x = logical(pt.x - p->offset.x, scale(p));
    e.y = logical(pt.y - p->offset.y, scale(p));
    YuiSignal signal = yui_feed(p->ui, e);
    if (e.type == YUI_INPUT_DOWN && yui_captured(p->ui)) {
        SetCapture(p->window);
        p->captured = GetCapture() == p->window;
        if (!p->captured) yui_feed(p->ui, (YuiInput){.type = YUI_INPUT_LOST});
    }
    if (e.type == YUI_INPUT_UP) release(p);
    return signal;
}
static YuiSignal text_event(YuiWin32 *p, const wchar_t *src, int n, bool preedit) {
    if (!yui_wants_text(p->ui)) return consumed(false);
    int bytes = n ? WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, src, n, NULL, 0, NULL, NULL) : 0;
    if ((n && !bytes) || bytes > 16777216) return consumed(true);
    char stack[256];
    char *s = bytes < (int)sizeof(stack) ? stack : malloc((size_t)bytes + 1);
    if (!s) return consumed(true);
    if (bytes) WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, src, n, s, bytes, NULL, NULL);
    int next = 0;
    for (int i = 0; i < bytes; i++) {
        if (s[i] == '\r') {
            if (i + 1 < bytes && s[i + 1] == '\n') continue;
            s[i] = '\n';
        }
        s[next++] = s[i];
    }
    s[next] = 0;
    YuiSignal r =
        yui_feed(p->ui, (YuiInput){.type = preedit ? YUI_INPUT_COMPOSE : YUI_INPUT_TEXT, .text = s});
    SecureZeroMemory(s, (size_t)bytes + 1);
    if (s != stack) free(s);
    return r;
}
void yui_win32_ime(YuiWin32 *p) {
    if (!p || !p->window || !yui_wants_text(p->ui)) return;
    YuiRect r = yui_caret_rect(p->ui);
    int dpi = scale(p);
    POINT caret = {p->offset.x + MulDiv(r.x, dpi, 96), p->offset.y + MulDiv(r.y, dpi, 96)};
    HIMC ime = ImmGetContext(p->window);
    if (!ime) return;
    COMPOSITIONFORM pos = {.dwStyle = CFS_POINT, .ptCurrentPos = caret};
    ImmSetCompositionWindow(ime, &pos);
    caret.y += MulDiv(r.h, dpi, 96);
    CANDIDATEFORM candidates = {.dwStyle = CFS_CANDIDATEPOS, .ptCurrentPos = caret};
    ImmSetCandidateWindow(ime, &candidates);
    ImmReleaseContext(p->window, ime);
}
static YuiSignal composition(YuiWin32 *p, LPARAM flags) {
    if (p->composing && p->ime_editor != yui_editor_token(p->ui)) return consumed(true);
    bool commit = (flags & GCS_RESULTSTR) != 0;
    DWORD what = commit ? GCS_RESULTSTR : GCS_COMPSTR;
    if (!yui_wants_text(p->ui) || !(flags & what)) return consumed(false);
    HIMC ime = ImmGetContext(p->window);
    if (!ime) return consumed(false);
    LONG bytes = ImmGetCompositionStringW(ime, what, NULL, 0);
    YuiSignal result = consumed(true);
    if (bytes >= 0 && bytes <= 1048576 && !(bytes & 1)) {
        wchar_t *wide = malloc((size_t)bytes + 2);
        if (wide && ImmGetCompositionStringW(ime, what, wide, (DWORD)bytes) == bytes)
            result = text_event(p, wide, bytes / 2, !commit);
        if (wide) SecureZeroMemory(wide, (size_t)bytes + 2);
        free(wide);
    }
    ImmReleaseContext(p->window, ime);
    return result;
}
static bool export_selection(YuiEdit *e, unsigned flags) {
    size_t n = yui_edit_copy(e, NULL, 0, flags);
    if (!n || n > INT_MAX) return false;
    const char *start = e->data + (e->caret < e->anchor ? e->caret : e->anchor);
    int units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, start, (int)n, NULL, 0);
    if (!units) return false;
    HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, ((size_t)units + 1) * sizeof(wchar_t));
    if (!data) return false;
    wchar_t *wide = GlobalLock(data);
    if (wide) {
        MultiByteToWideChar(CP_UTF8, 0, start, (int)n, wide, units);
        wide[units] = 0;
        GlobalUnlock(data);
        if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, data)) return true;
    }
    GlobalFree(data);
    return false;
}
static YuiSignal clipboard(YuiWin32 *p, YuiSignal result) {
    const YuiNode *node = yui_find(p->ui, result.id);
    if (!node || !node->spec.edit || !OpenClipboard(p->window)) return consumed(true);
    if (result.intent == YUI_PASTE) {
        HANDLE block = GetClipboardData(CF_UNICODETEXT);
        size_t cap = block ? GlobalSize(block) / sizeof(wchar_t) : 0;
        const wchar_t *wide = block && cap && cap <= 16777216 ? GlobalLock(block) : NULL;
        if (wide) {
            size_t units = 0;
            while (units < cap && wide[units]) ++units;
            if (units && units < cap) result = text_event(p, wide, (int)units, false);
            GlobalUnlock(block);
        }
    } else if (export_selection(node->spec.edit, node->spec.flags) && result.intent == YUI_CUT) {
        if (yui_edit_text(node->spec.edit, "", 0, node->spec.flags)) {
            p->ui->dirty = true;
            result.intent = YUI_CHANGE;
        }
    }
    CloseClipboard();
    return result;
}
YuiSignal yui_win32_message(YuiWin32 *p, UINT message, WPARAM w, LPARAM l) {
    if (!p || !p->ui || !p->window) return consumed(false);
    Yui *ui = p->ui;
    switch (message) {
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_LBUTTONUP:
    case WM_MOUSEWHEEL:
        return pointer(p, message, w, l);
    case WM_MOUSELEAVE:
        p->tracking = false;
        if (!p->captured) {
            ui->hover = 0;
            ui->dirty = true;
        }
        break;
    case WM_CAPTURECHANGED:
        if (!p->captured) break;
        p->captured = false;
        return yui_feed(ui, (YuiInput){.type = YUI_INPUT_LOST});
    case WM_CANCELMODE:
    case WM_KILLFOCUS:
        p->surrogate = 0;
        p->surrogate_editor = p->ime_editor = 0;
        p->composing = false;
        release(p);
        memset(p->owned, 0, sizeof(p->owned));
        yui_feed(ui, (YuiInput){.type = YUI_INPUT_BLUR});
        break;
    case WM_IME_STARTCOMPOSITION:
        p->ime_editor = yui_editor_token(ui);
        p->composing = p->ime_editor != 0;
        if (p->composing) yui_win32_ime(p);
        return consumed(p->composing);
    case WM_IME_COMPOSITION:
        return composition(p, l);
    case WM_IME_ENDCOMPOSITION:
        p->composing = false;
        if (!p->ime_editor || p->ime_editor != yui_editor_token(ui)) return consumed(true);
        p->ime_editor = 0;
        return text_event(p, L"", 0, true);
    case WM_CHAR: {
        if (!yui_wants_text(ui)) {
            p->surrogate = 0;
            return consumed(false);
        }
        if (w < 32 || w == 127) return consumed(true);
        if (IS_HIGH_SURROGATE(w)) {
            p->surrogate_editor = yui_editor_token(ui);
            p->surrogate = (wchar_t)w;
            return consumed(true);
        }
        wchar_t units[2] = {p->surrogate, (wchar_t)w};
        p->surrogate = 0;
        if (IS_LOW_SURROGATE(w))
            return units[0] && p->surrogate_editor == yui_editor_token(ui)
                       ? text_event(p, units, 2, false)
                       : consumed(true);
        return text_event(p, units + 1, 1, false);
    }
    case WM_KEYDOWN:
    case WM_KEYUP: {
        YuiKey key = yui_win32_key(w);
        bool up = message == WM_KEYUP;
        YuiSignal r = yui_feed(ui, (YuiInput){.type = up ? YUI_INPUT_KEY_UP : YUI_INPUT_KEY,
                                              .key = key,
                                              .modifiers = modifiers(p, l)});
        if (w < 256) {
            bool owned = p->owned[w] != 0;
            p->owned[w] = (unsigned char)(!up && (r.handled || owned));
            if (up) return consumed(owned);
            if (owned && !r.handled) return consumed(true);
        }
        if (r.intent == YUI_COPY || r.intent == YUI_PASTE || r.intent == YUI_CUT) return clipboard(p, r);
        return r;
    }
    }
    return consumed(false);
}
