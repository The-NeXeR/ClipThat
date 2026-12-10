#include "historyWindow.h"
#include "uiApp.h"

bool historyWindowCreate(HINSTANCE hInstance) {
    (void)hInstance;
    return uiAppCreate();
}

void historyWindowRefresh(const ClipboardEntry* head) {
    uiAppRefresh(head);
}

void historyWindowShow(const ClipboardEntry* head, HWND targetWindow) {
    uiAppShow(head, (void*)targetWindow);
}

void historyWindowHide(void) {
    uiAppHide();
}

bool historyWindowIsVisible(void) {
    return uiAppIsVisible();
}

void historyWindowTick(void) {
    uiAppTick();
}

void historyWindowShutdown(void) {
    uiAppShutdown();
}
