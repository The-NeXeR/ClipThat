#ifndef UI_APP_H
#define UI_APP_H

#include <stdbool.h>

struct ClipboardEntry;
struct UiState;
struct UiFonts;

bool uiAppCreate(void);
void uiAppShow(const struct ClipboardEntry* head, void* targetHwnd);
void uiAppHide(void);
void uiAppRefresh(const struct ClipboardEntry* head);
bool uiAppIsVisible(void);
void uiAppTick(void);
void uiAppShutdown(void);

/* Shared helpers for uiSmokeTest.c */
struct UiState* uiAppGetState(void);
const struct UiFonts* uiAppGetFonts(void);
void uiAppRenderTestFrame(float simMouseX, float simMouseY, float fixedDt);

int uiAppRunSmokeTest(void);

#endif /* UI_APP_H */
