#ifndef UI_RENDERER_H
#define UI_RENDERER_H

#include <stdbool.h>
#include "raylib.h"
#include "clay.h"
#include "uiTypes.h"
#include "uiTheme.h"

typedef struct UiFonts {
    Font fonts[UI_FONT_COUNT];
    bool loaded;
} UiFonts;

bool uiRendererLoadFonts(UiFonts* outFonts);
void uiRendererUnloadFonts(UiFonts* fonts);

void uiRendererFitText(const UiFonts* fonts, uint16_t fontId, float fontSize, float maxWidth, const char* src, char* dst, size_t dstSize);
Clay_Dimensions uiRendererMeasureText(Clay_StringSlice text, Clay_TextElementConfig* config, void* userData);
void uiRendererDrawCommands(Clay_RenderCommandArray commands, UiState* state, const UiFonts* fonts);

#endif /* UI_RENDERER_H */
