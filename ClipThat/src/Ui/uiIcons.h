#ifndef UI_ICONS_H
#define UI_ICONS_H

#include "raylib.h"
#include "uiTypes.h"

void uiDrawIcon(UiIconType icon, Rectangle bounds, Color color);
void uiDrawSearchIconAnimated(Rectangle bounds, Color color, float animT);

#endif /* UI_ICONS_H */
