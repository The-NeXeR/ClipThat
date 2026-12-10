#include <windows.h>
#include "mainWindow.h"
#include "historyWindow.h"
#include "startup.h"
#include "trayIcon.h"
#include "singleInstanceguard.h"
#include "settings.h"
#include "updater.h"
#include "uiApp.h"
#include "uiPlatform.h"
#include <stdio.h>
#include <string.h>

#ifdef _MSC_VER
__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
#endif

int WINAPI WinMain(
    _In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPSTR lpCmdLine,
    _In_ int nCmdShow
)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(nCmdShow);
    uiPlatformEnableDpiAwareness();
    if (lpCmdLine != NULL && strstr(lpCmdLine, "--smoke-test") != NULL) {
        return uiAppRunSmokeTest();
    }

    wchar_t updatedVer[32] = { 0 };
    bool wasUpdated = updaterParseUpdatedArg(lpCmdLine, updatedVer, 32);
    bool noUpdate = (lpCmdLine != NULL && strstr(lpCmdLine, "--no-update") != NULL);

    updaterCleanupOldBinary(wasUpdated);

    bool alreadyRunning = singleInstanceGuard();
    if (alreadyRunning && wasUpdated) {
        for (int i = 0; i < 30; i++) {
            singleInstanceRelease();
            Sleep(100);
            alreadyRunning = singleInstanceGuard();
            if (!alreadyRunning) { break; }
        }
    }
    if (alreadyRunning) {
        HWND existingW = FindWindowW(MAIN_WINDOW_CLASS_NAME, NULL);
        if (existingW != NULL) {
            PostMessageW(existingW, WM_CLIPTHAT_SHOW, 0, 0);
        }
        singleInstanceRelease();
        return 0;
    }

    bool firstRun = !settingsLoad();
    if (!wasUpdated && !noUpdate && settingsGet()->autoUpdate) {
        if (updaterCheckAndApply(singleInstanceRelease, singleInstanceGuard)) {
            return 0;
        }
    }
    if (!historyWindowCreate(hInstance)) {
        MessageBoxW(NULL, L"Failed to create the history window.", L"ClipThat - Startup Error", MB_ICONERROR);
        return 1;
    }
    if (!mainWindowCreate(hInstance)) {
        historyWindowShutdown();
        return 1;
    }
    if (settingsGet()->startWithWindows) {
        if (!startupEnable()) {
            OutputDebugStringW(L"WinMain: failed to register ClipThat for Windows startup.\n");
        }
    }
    else if (!startupDisable()) {
        OutputDebugStringW(L"WinMain: failed to unregister ClipThat from Windows startup.\n");
    }
    if (wasUpdated) {
        wchar_t msg[256];
        swprintf_s(msg, 256, L"ClipThat has been updated to v%s and is ready to use.", updatedVer);
        if (!trayIconNotify(L"ClipThat Updated", msg)) {
            OutputDebugStringW(L"WinMain: failed to show the post-update tray notification.\n");
        }
    }
    else if (firstRun) {
        wchar_t hotkeyText[64];
        settingsHotkeyText(hotkeyText, 64);
        wchar_t hint[256];
        swprintf_s(hint, 256, L"ClipThat is running in your system tray. Press %s to open your clipboard history.", hotkeyText);
        if (!trayIconNotify(L"ClipThat", hint)) {
            OutputDebugStringW(L"WinMain: failed to show the first-run tray notification.\n");
        }
    }
    MSG msg = { 0 };
    while (!mainWindowShouldExit()) {
        if (historyWindowIsVisible()) {
            historyWindowTick();
        }
        else {
            BOOL ret = GetMessageW(&msg, NULL, 0, 0);
            if (ret <= 0) {
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    historyWindowShutdown();
    singleInstanceRelease();
    return (int)msg.wParam;
}
