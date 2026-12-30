#ifndef YUI_THEME_DATA_H
#define YUI_THEME_DATA_H
#include <stdint.h>
#define YUI_THEME_VERSION 1
#define YUI_THEME_COLORS(X) X(paper) X(sidebar) X(surface) X(ink) X(sub) X(quiet) X(line) \
    X(active) X(hover) X(tint) X(jade) X(bright) X(press) X(primaryHover) X(primaryDown) X(warn) \
    X(warnHover) X(softWarn) X(disabled) X(disabledInk) X(composerLine) X(focusedLine) X(shadow) \
    X(logoAlt) X(amber) X(overlay) X(online) X(offline) X(onOverlay) X(overlayMuted) X(track)
typedef struct {
    uint32_t paper;
    uint32_t sidebar;
    uint32_t surface;
    uint32_t ink;
    uint32_t sub;
    uint32_t quiet;
    uint32_t line;
    uint32_t active;
    uint32_t hover;
    uint32_t tint;
    uint32_t jade;
    uint32_t bright;
    uint32_t press;
    uint32_t primaryHover;
    uint32_t primaryDown;
    uint32_t warn;
    uint32_t warnHover;
    uint32_t softWarn;
    uint32_t disabled;
    uint32_t disabledInk;
    uint32_t composerLine;
    uint32_t focusedLine;
    uint32_t shadow;
    uint32_t logoAlt;
    uint32_t amber;
    uint32_t overlay;
    uint32_t online;
    uint32_t offline;
    uint32_t onOverlay;
    uint32_t overlayMuted;
    uint32_t track;
    int radius;
    int fieldRadius;
    int cardRadius;
    int composerRadius;
    int rowRadius;
    int motionMs;
    int bodySize;
    int smallSize;
    int inputSize;
    int iconSize;
    int actionSize;
    int touchSize;
} YuiTheme;
/* Shared literals let a standalone choice painter omit the rest of the theme. */
#define YUI_DEFAULT_SURFACE 0xffffff
#define YUI_DEFAULT_LINE 0xdfe5df
#define YUI_DEFAULT_INK 0x222824
#define YUI_DEFAULT_SUB 0x58655e
#define YUI_DEFAULT_JADE 0x166453
#define YUI_DEFAULT_TINT 0xe7f2ed
#define YUI_DEFAULT_HOVER 0xeaf0eb
#define YUI_DEFAULT_PRESS 0xd5e7dd
#define YUI_DEFAULT_FIELD_RADIUS 10
#define YUI_DEFAULT_ROW_RADIUS 8
#define YUI_THEME_INITIALIZER {0xfdfdfc, 0xf3f4f1, YUI_DEFAULT_SURFACE, YUI_DEFAULT_INK, \
    YUI_DEFAULT_SUB, 0x67756d, YUI_DEFAULT_LINE, 0xe4ebe5, YUI_DEFAULT_HOVER, YUI_DEFAULT_TINT, \
    YUI_DEFAULT_JADE, 0x18715e, YUI_DEFAULT_PRESS, 0x105746, 0x0b493a, 0xa34430, 0x873428, \
    0xfcf0e9, 0xeaf0ec, 0x829088, 0xd7dfd9, 0x8fb6a4, 0xeef1ee, 0x87cdb0, 0xb97720, 0x153b35, \
    0x91e1bc, 0xadc1b8, 0xfbfdfb, 0xb6d4cc, 0x395b55, 9, YUI_DEFAULT_FIELD_RADIUS, 16, 19, \
    YUI_DEFAULT_ROW_RADIUS, 120, 14, 13, 16, 17, 19, 44}
#endif
