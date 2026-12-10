#ifndef SETTINGS_H
#define SETTINGS_H
#include <stdbool.h>
#include <wchar.h>
#include <stddef.h>

#define CLIP_MOD_ALT     0x0001u
#define CLIP_MOD_CONTROL 0x0002u
#define CLIP_MOD_SHIFT   0x0004u
#define CLIP_MOD_WIN     0x0008u

typedef struct ShortcutBinding {
	unsigned int modifiers;
	unsigned int vk;
} ShortcutBinding;

typedef enum ShortcutAction {
	SHORTCUT_PASTE = 0,
	SHORTCUT_PLAIN_PASTE,
	SHORTCUT_PIN,
	SHORTCUT_DELETE
} ShortcutAction;

typedef struct Settings {
	int ramHistoryCount;
	int dbHistoryCount;
	int searchResultLimit;
	int maxEntryChars;
	unsigned int hotkeyModifiers;
	unsigned int hotkeyKey;
	bool startWithWindows;
	bool autoUpdate;
	ShortcutBinding shortcutPaste;
	ShortcutBinding shortcutPlainPaste;
	ShortcutBinding shortcutPin;
	ShortcutBinding shortcutDelete;
} Settings;

bool settingsLoad(void);
bool settingsSave(void);
const Settings* settingsGet(void);
void settingsHotkeyText(wchar_t* buffer, size_t bufferSize);
void settingsSetShortcut(ShortcutAction action, ShortcutBinding binding);
void settingsFormatKeyLabel(unsigned int vk, char* buffer, size_t bufferSize);

#endif // !SETTINGS_H
