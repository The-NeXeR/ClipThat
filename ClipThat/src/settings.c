#include "settings.h"
#include <Windows.h>
#include "path.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>


#define DEFAULT_RAM_HISTORY_COUNT 50
#define DEFAULT_DB_HISTORY_COUNT 15000
#define DEFAULT_SEARCH_RESULT_LIMIT 1000
#define DEFAULT_MAX_ENTRY_CHARS 100000
#define DEFAULT_HOTKEY_MODIFIERS (MOD_CONTROL | MOD_ALT)
#define DEFAULT_HOTKEY_KEY 0x48

static Settings current = {
	DEFAULT_RAM_HISTORY_COUNT,
	DEFAULT_DB_HISTORY_COUNT,
	DEFAULT_SEARCH_RESULT_LIMIT,
	DEFAULT_MAX_ENTRY_CHARS,
	DEFAULT_HOTKEY_MODIFIERS,
	DEFAULT_HOTKEY_KEY,
	true,
	true,
	{ 0, VK_RETURN },
	{ MOD_SHIFT, VK_RETURN },
	{ MOD_CONTROL, 'P' },
	{ 0, VK_DELETE }
};

static char asciiLowerCase(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c; }

static bool equalIgnoreCase(const char* a, const char* b) {
	while (*a != '\0' && *b != '\0') {
		if (asciiLowerCase(*a) != asciiLowerCase(*b)) return false;
		a++;
		b++;
	}
	return *a == '\0' && *b == '\0';
}

static bool parseDigits(const char* text, long* outValue) {
	if (text == NULL || *text == '\0') return false;
	long value = 0;
	for (const char* ptr = text; *ptr != '\0'; ptr++) {
		if (*ptr < '0' || *ptr > '9') return false;
		value = value * 10 + (*ptr - '0');
		if (value > 1000000) return false;
	}
	*outValue = value;
	return true;
}

static bool parseBoolean(const char* value, bool* outValue) {
	if (equalIgnoreCase(value, "true") || equalIgnoreCase(value, "yes") || strcmp(value, "1") == 0) {
		*outValue = true;
		return true;
	}
	if (equalIgnoreCase(value, "false") || equalIgnoreCase(value, "no") || strcmp(value, "0") == 0) {
		*outValue = false;
		return true;
	}
	return false;
}

static bool parseModifiers(const char* value, unsigned int* outValue) {
	long number = 0;
	if (parseDigits(value, &number)) {
		unsigned int mask = (unsigned int)number & 0xF;
		if (mask == 0) return false;
		*outValue = mask;
		return true;
	}
	unsigned int result = 0;
	const char* ptr = value;
	while (*ptr != '\0') {
		while (*ptr == '+' || *ptr == ',' || *ptr == ' ' || *ptr == '\t') { ptr++; }
		if (*ptr == '\0') { break; }
		const char* word = ptr;
		while (*ptr != '\0' && *ptr != '+' && *ptr != ',' && *ptr != ' ' && *ptr != '\t') { ptr++; }
		size_t wordLength = (size_t)(ptr - word);
		char wordBuffer[16];
		if (wordLength == 0 || wordLength >= sizeof(wordBuffer)) return false;
		for (size_t i = 0; i < wordLength; i++) { wordBuffer[i] = asciiLowerCase(word[i]); }
		wordBuffer[wordLength] = '\0';
		if (strcmp(wordBuffer, "ctrl") == 0 || strcmp(wordBuffer, "control") == 0) result |= MOD_CONTROL;
		else if (strcmp(wordBuffer, "alt") == 0) result |= MOD_ALT;
		else if (strcmp(wordBuffer, "shift") == 0) result |= MOD_SHIFT;
		else if (strcmp(wordBuffer, "win") == 0 || strcmp(wordBuffer, "windows") == 0) result |= MOD_WIN;
		else return false;
	}
	if (result == 0) return false;
	*outValue = result;
	return true;
}
static bool modifierVKchecker(unsigned int vk) {
	return vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN || (vk >= VK_LSHIFT && vk <= VK_RMENU);
}
static bool parseKeys(const char* value, unsigned int* outValue) {
	if (value == NULL || outValue == NULL) { return false; }
	size_t length = strlen(value);
	if (length == 1) {
		char c = value[0];
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
			*outValue = (unsigned int)(c >= 'a' ? c - 32 : c);
			return true;
		}
		if (c >= '0' && c <= '9') {
			*outValue = (unsigned int)c;
			return true;
		}
		return false;
	}
	long number = 0;
	if (length >= 2 && (value[0] == 'F' || value[0] == 'f')) {
		if (parseDigits(value + 1, &number) && number >= 1 && number <= 24) {
			*outValue = (unsigned int)(0x70 + number - 1);
			return true;
		}
		return false;
	}
	if (parseDigits(value, &number)) {
		if (number >= 0x08 && number <= 0xFE && !modifierVKchecker((unsigned int)number)) {
			*outValue = (unsigned int)number;
			return true;
		}
		return false;
	}
	return false;
}

static bool parseNamedKey(const char* word, unsigned int* outVk) {
	if (word == NULL || outVk == NULL || word[0] == '\0') { return false; }
	if (equalIgnoreCase(word, "enter") || equalIgnoreCase(word, "return")) { *outVk = VK_RETURN; return true; }
	if (equalIgnoreCase(word, "del") || equalIgnoreCase(word, "delete")) { *outVk = VK_DELETE; return true; }
	if (equalIgnoreCase(word, "back") || equalIgnoreCase(word, "backspace")) { *outVk = VK_BACK; return true; }
	if (equalIgnoreCase(word, "space") || equalIgnoreCase(word, "spc")) { *outVk = VK_SPACE; return true; }
	if (equalIgnoreCase(word, "tab")) { *outVk = VK_TAB; return true; }
	if (equalIgnoreCase(word, "esc") || equalIgnoreCase(word, "escape")) { *outVk = VK_ESCAPE; return true; }
	if (equalIgnoreCase(word, "ins") || equalIgnoreCase(word, "insert")) { *outVk = VK_INSERT; return true; }
	if (equalIgnoreCase(word, "home")) { *outVk = VK_HOME; return true; }
	if (equalIgnoreCase(word, "end")) { *outVk = VK_END; return true; }
	if (equalIgnoreCase(word, "pgup") || equalIgnoreCase(word, "pageup")) { *outVk = VK_PRIOR; return true; }
	if (equalIgnoreCase(word, "pgdn") || equalIgnoreCase(word, "pagedown")) { *outVk = VK_NEXT; return true; }
	return parseKeys(word, outVk);
}

static bool parseShortcutBinding(const char* value, ShortcutBinding* outBinding) {
	if (value == NULL || outBinding == NULL || value[0] == '\0') { return false; }
	unsigned int mods = 0;
	unsigned int vk = 0;
	bool hasKey = false;
	const char* ptr = value;
	while (*ptr != '\0') {
		while (*ptr == '+' || *ptr == ',' || *ptr == ' ' || *ptr == '\t') { ptr++; }
		if (*ptr == '\0') { break; }
		const char* word = ptr;
		while (*ptr != '\0' && *ptr != '+' && *ptr != ',' && *ptr != ' ' && *ptr != '\t') { ptr++; }
		size_t wordLen = (size_t)(ptr - word);
		char tok[24];
		if (wordLen == 0 || wordLen >= sizeof(tok)) { return false; }
		for (size_t i = 0; i < wordLen; i++) { tok[i] = asciiLowerCase(word[i]); }
		tok[wordLen] = '\0';

		if (strcmp(tok, "ctrl") == 0 || strcmp(tok, "control") == 0) { mods |= MOD_CONTROL; }
		else if (strcmp(tok, "alt") == 0) { mods |= MOD_ALT; }
		else if (strcmp(tok, "shift") == 0) { mods |= MOD_SHIFT; }
		else if (strcmp(tok, "win") == 0 || strcmp(tok, "windows") == 0) { mods |= MOD_WIN; }
		else {
			if (hasKey || !parseNamedKey(tok, &vk)) { return false; }
			hasKey = true;
		}
	}
	if (!hasKey) { return false; }
	outBinding->modifiers = mods;
	outBinding->vk = vk;
	return true;
}

static void applyCount(const char* value, int* target, int fallback, int minimum, int maximum) {
	long parsed = 0;
	if (parseDigits(value, &parsed) && parsed >= minimum && parsed <= maximum) { *target = (int)parsed; }
	else { *target = fallback; }
}

static void applyLine(const char* line) {
	while (*line == ' ' || *line == '\t') { line++; }
	if (*line == '\0' || *line == '#' || *line == ';') { return; }
	const char* equals = strchr(line, '=');
	if (equals == NULL) { return; }
	size_t nameLength = (size_t)(equals - line);
	char name[32];
	if (nameLength == 0 || nameLength >= sizeof(name)) { return; }
	memcpy(name, line, nameLength);
	name[nameLength] = '\0';
	size_t start = 0;
	while (name[start] == ' ' || name[start] == '\t') { start++; }
	if (start > 0) { memmove(name, name + start, strlen(name) - start + 1); }
	size_t end = strlen(name);
	while (end > 0 && (name[end - 1] == ' ' || name[end - 1] == '\t')) { end--; }
	name[end] = '\0';
	if (name[0] == '\0') { return; }
	for (char* p = name; *p != '\0'; p++) { *p = asciiLowerCase(*p); }

	const char* value = equals + 1;
	while (*value == ' ' || *value == '\t') { value++; }
	size_t valueLength = strlen(value);
	while (valueLength > 0 && (value[valueLength - 1] == ' ' || value[valueLength - 1] == '\t')) { valueLength--; }
	char valueBuffer[256];
	if (valueLength >= sizeof(valueBuffer)) { return; }
	memcpy(valueBuffer, value, valueLength);
	valueBuffer[valueLength] = '\0';

	if (strcmp(name, "ramhistorycount") == 0) {
		applyCount(valueBuffer, &current.ramHistoryCount, DEFAULT_RAM_HISTORY_COUNT, 5, 500);
	}
	else if (strcmp(name, "dbhistorycount") == 0) {
		applyCount(valueBuffer, &current.dbHistoryCount, DEFAULT_DB_HISTORY_COUNT, 100, 100000);
	}
	else if (strcmp(name, "searchresultlimit") == 0) {
		applyCount(valueBuffer, &current.searchResultLimit, DEFAULT_SEARCH_RESULT_LIMIT, 50, 5000);
	}
	else if (strcmp(name, "maxentrychars") == 0) {
		applyCount(valueBuffer, &current.maxEntryChars, DEFAULT_MAX_ENTRY_CHARS, 100, 1000000);
	}
	else if (strcmp(name, "startwithwindows") == 0) {
		if (!parseBoolean(valueBuffer, &current.startWithWindows)) { current.startWithWindows = true; }
	}
	else if (strcmp(name, "autoupdate") == 0) {
		if (!parseBoolean(valueBuffer, &current.autoUpdate)) { current.autoUpdate = true; }
	}
	else if (strcmp(name, "hotkeymodifiers") == 0) {
		if (!parseModifiers(valueBuffer, &current.hotkeyModifiers)) { current.hotkeyModifiers = DEFAULT_HOTKEY_MODIFIERS; }
	}
	else if (strcmp(name, "hotkeykey") == 0) {
		if (!parseKeys(valueBuffer, &current.hotkeyKey)) { current.hotkeyKey = DEFAULT_HOTKEY_KEY; }
	}
	else if (strcmp(name, "shortcutpaste") == 0) {
		ShortcutBinding b;
		if (parseShortcutBinding(valueBuffer, &b)) { current.shortcutPaste = b; }
	}
	else if (strcmp(name, "shortcutplainpaste") == 0) {
		ShortcutBinding b;
		if (parseShortcutBinding(valueBuffer, &b)) { current.shortcutPlainPaste = b; }
	}
	else if (strcmp(name, "shortcutpin") == 0) {
		ShortcutBinding b;
		if (parseShortcutBinding(valueBuffer, &b)) { current.shortcutPin = b; }
	}
	else if (strcmp(name, "shortcutdelete") == 0) {
		ShortcutBinding b;
		if (parseShortcutBinding(valueBuffer, &b)) { current.shortcutDelete = b; }
	}
}

static bool readFile(const wchar_t* path, char** data, size_t* length) {
	FILE* file = NULL;
	if (_wfopen_s(&file, path, L"rb") != 0 || file == NULL) { return false; }
	if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return false; }
	long size = ftell(file);
	if (size < 0 || size > 65536) { fclose(file); return false; }
	rewind(file);
	char* buffer = malloc((size_t)size + 1);
	if (buffer == NULL) { fclose(file); return false; }
	size_t read = fread(buffer, 1, (size_t)size, file);
	fclose(file);
	buffer[read] = '\0';
	*data = buffer;
	*length = read;
	return true;
}

static void buildModifiersText(unsigned int modifiers, char* buffer, size_t bufferSize) {
	if (buffer == NULL || bufferSize == 0) { return; }
	const char* labels[4] = { "Ctrl", "Alt", "Shift", "Win" };
	const unsigned int flags[4] = { MOD_CONTROL, MOD_ALT, MOD_SHIFT, MOD_WIN };
	size_t offset = 0;
	for (int i = 0; i < 4; i++) {
		if ((modifiers & flags[i]) != 0) {
			size_t labelLength = strlen(labels[i]);
			size_t needed = (offset > 0 ? 1 : 0) + labelLength;
			if (offset + needed >= bufferSize) { break; }
			if (offset > 0) { buffer[offset++] = '+'; }
			memcpy(buffer + offset, labels[i], labelLength);
			offset += labelLength;
		}
	}
	buffer[offset] = '\0';
}

static void buildKeyText(unsigned int key, char* buffer, size_t bufferSize) {
	if (buffer == NULL || bufferSize == 0) { return; }
	if (key == VK_RETURN) { _snprintf_s(buffer, bufferSize, _TRUNCATE, "Enter"); return; }
	if (key == VK_DELETE) { _snprintf_s(buffer, bufferSize, _TRUNCATE, "Del"); return; }
	if (key == VK_BACK) { _snprintf_s(buffer, bufferSize, _TRUNCATE, "Back"); return; }
	if (key == VK_SPACE) { _snprintf_s(buffer, bufferSize, _TRUNCATE, "Space"); return; }
	if (key == VK_TAB) { _snprintf_s(buffer, bufferSize, _TRUNCATE, "Tab"); return; }
	if (key == VK_ESCAPE) { _snprintf_s(buffer, bufferSize, _TRUNCATE, "Esc"); return; }
	if (key == VK_INSERT) { _snprintf_s(buffer, bufferSize, _TRUNCATE, "Ins"); return; }
	if (key == VK_HOME) { _snprintf_s(buffer, bufferSize, _TRUNCATE, "Home"); return; }
	if (key == VK_END) { _snprintf_s(buffer, bufferSize, _TRUNCATE, "End"); return; }
	if (key == VK_PRIOR) { _snprintf_s(buffer, bufferSize, _TRUNCATE, "PgUp"); return; }
	if (key == VK_NEXT) { _snprintf_s(buffer, bufferSize, _TRUNCATE, "PgDn"); return; }
	if ((key >= 0x30 && key <= 0x39) || (key >= 0x41 && key <= 0x5A)) {
		if (bufferSize >= 2) {
			buffer[0] = (char)key;
			buffer[1] = '\0';
		}
		else {
			buffer[0] = '\0';
		}
		return;
	}
	if (key >= 0x70 && key <= 0x87) {
		_snprintf_s(buffer, bufferSize, _TRUNCATE, "F%u", key - 0x70 + 1);
		return;
	}
	_snprintf_s(buffer, bufferSize, _TRUNCATE, "%u", key);
}

static void buildShortcutText(ShortcutBinding binding, char* buffer, size_t bufferSize) {
	if (buffer == NULL || bufferSize == 0) { return; }
	char mods[32];
	char key[16];
	buildModifiersText(binding.modifiers, mods, sizeof(mods));
	buildKeyText(binding.vk, key, sizeof(key));
	if (mods[0] != '\0') {
		_snprintf_s(buffer, bufferSize, _TRUNCATE, "%s+%s", mods, key);
	}
	else {
		_snprintf_s(buffer, bufferSize, _TRUNCATE, "%s", key);
	}
}



bool settingsLoad(void) {
	wchar_t* path = NULL;
	if (!getLocalFilePath(L"settings.ini", &path)) { return false; }
	char* data = NULL;
	size_t length = 0;
	bool existed = readFile(path, &data, &length);
	free(path);
	if (existed) {
		const char* cursor = data;
		const char* fileEnd = data + length;
		while (cursor < fileEnd) {
			const char* lineEnd = memchr(cursor, '\n', (size_t)(fileEnd - cursor));
			size_t lineLength = (lineEnd != NULL) ? (size_t)(lineEnd - cursor) : (size_t)(fileEnd - cursor);
			if (lineLength < 512) {
				char line[512];
				memcpy(line, cursor, lineLength);
				line[lineLength] = '\0';
				size_t trim = lineLength;
				while (trim > 0 && (line[trim - 1] == '\r' || line[trim - 1] == ' ' || line[trim - 1] == '\t')) { trim--; }
				line[trim] = '\0';
				applyLine(line);
			}
			cursor = (lineEnd != NULL) ? lineEnd + 1 : fileEnd;
		}
		free(data);
	}
	else {
		settingsSave();
	}
	return existed;
}

bool settingsSave(void) {
	wchar_t* path = NULL;
	if (!getLocalFilePath(L"settings.ini", &path)) { return false; }
	size_t pathLength = wcslen(path);
	wchar_t* tempPath = malloc((pathLength + 5) * sizeof(wchar_t));
	if (tempPath == NULL) { free(path); return false; }
	wcscpy_s(tempPath, pathLength + 5, path);
	wcscat_s(tempPath, pathLength + 5, L".tmp");
	FILE* file = NULL;
	if (_wfopen_s(&file, tempPath, L"wb") != 0 || file == NULL) {
		free(tempPath);
		free(path);
		return false;
	}
	char modifiersText[32];
	char keyText[16];
	char pasteText[48];
	char plainText[48];
	char pinText[48];
	char delText[48];
	buildModifiersText(current.hotkeyModifiers, modifiersText, sizeof(modifiersText));
	buildKeyText(current.hotkeyKey, keyText, sizeof(keyText));
	buildShortcutText(current.shortcutPaste, pasteText, sizeof(pasteText));
	buildShortcutText(current.shortcutPlainPaste, plainText, sizeof(plainText));
	buildShortcutText(current.shortcutPin, pinText, sizeof(pinText));
	buildShortcutText(current.shortcutDelete, delText, sizeof(delText));
	int written = fprintf(file,
		"# ClipThat settings - edit and restart to apply\r\n"
		"ramHistoryCount=%d\r\n"
		"dbHistoryCount=%d\r\n"
		"searchResultLimit=%d\r\n"
		"maxEntryChars=%d\r\n"
		"startWithWindows=%s\r\n"
		"autoUpdate=%s\r\n"
		"hotkeyModifiers=%s\r\n"
		"hotkeyKey=%s\r\n"
		"shortcutPaste=%s\r\n"
		"shortcutPlainPaste=%s\r\n"
		"shortcutPin=%s\r\n"
		"shortcutDelete=%s\r\n",
		current.ramHistoryCount,
		current.dbHistoryCount,
		current.searchResultLimit,
		current.maxEntryChars,
		current.startWithWindows ? "true" : "false",
		current.autoUpdate ? "true" : "false",
		modifiersText,
		keyText,
		pasteText,
		plainText,
		pinText,
		delText);
	bool ok = (written > 0);
	if (fclose(file) != 0) { ok = false; }
	if (ok) {
		ok = MoveFileExW(tempPath, path, MOVEFILE_REPLACE_EXISTING) != 0;
	}
	if (!ok) { DeleteFileW(tempPath); }
	free(tempPath);
	free(path);
	return ok;
}


const Settings* settingsGet(void) {
	return &current;
}

void settingsHotkeyText(wchar_t* buffer, size_t bufferSize) {
	if (buffer == NULL || bufferSize == 0) { return; }
	char modifiersText[32];
	char keyText[16];
	wchar_t wideModifiers[32];
	wchar_t wideKey[16];
	buildModifiersText(current.hotkeyModifiers, modifiersText, sizeof(modifiersText));
	buildKeyText(current.hotkeyKey, keyText, sizeof(keyText));
	size_t modifiersLength = strlen(modifiersText);
	size_t keyLength = strlen(keyText);
	for (size_t i = 0; i < modifiersLength; i++) { wideModifiers[i] = (wchar_t)modifiersText[i]; }
	wideModifiers[modifiersLength] = L'\0';
	for (size_t i = 0; i < keyLength; i++) { wideKey[i] = (wchar_t)keyText[i]; }
	wideKey[keyLength] = L'\0';
	_snwprintf_s(buffer, bufferSize, _TRUNCATE, L"%s+%s", wideModifiers, wideKey);
}

void settingsSetShortcut(ShortcutAction action, ShortcutBinding binding) {
	if (binding.vk == 0) { return; }
	switch (action) {
	case SHORTCUT_PASTE: current.shortcutPaste = binding; break;
	case SHORTCUT_PLAIN_PASTE: current.shortcutPlainPaste = binding; break;
	case SHORTCUT_PIN: current.shortcutPin = binding; break;
	case SHORTCUT_DELETE: current.shortcutDelete = binding; break;
	}
}

void settingsFormatKeyLabel(unsigned int vk, char* buffer, size_t bufferSize) {
	if (buffer == NULL || bufferSize == 0) { return; }
	switch (vk) {
	case VK_RETURN: _snprintf_s(buffer, bufferSize, _TRUNCATE, "ENT"); return;
	case VK_DELETE: _snprintf_s(buffer, bufferSize, _TRUNCATE, "DEL"); return;
	case VK_BACK:   _snprintf_s(buffer, bufferSize, _TRUNCATE, "BACK"); return;
	case VK_SPACE:  _snprintf_s(buffer, bufferSize, _TRUNCATE, "SPC"); return;
	case VK_TAB:    _snprintf_s(buffer, bufferSize, _TRUNCATE, "TAB"); return;
	case VK_ESCAPE: _snprintf_s(buffer, bufferSize, _TRUNCATE, "ESC"); return;
	case VK_INSERT: _snprintf_s(buffer, bufferSize, _TRUNCATE, "INS"); return;
	case VK_HOME:   _snprintf_s(buffer, bufferSize, _TRUNCATE, "HOME"); return;
	case VK_END:    _snprintf_s(buffer, bufferSize, _TRUNCATE, "END"); return;
	case VK_PRIOR:  _snprintf_s(buffer, bufferSize, _TRUNCATE, "PGUP"); return;
	case VK_NEXT:   _snprintf_s(buffer, bufferSize, _TRUNCATE, "PGDN"); return;
	default: break;
	}
	if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) {
		if (bufferSize >= 2) {
			buffer[0] = (char)vk;
			buffer[1] = '\0';
		}
		else {
			buffer[0] = '\0';
		}
		return;
	}
	if (vk >= 0x70 && vk <= 0x87) {
		_snprintf_s(buffer, bufferSize, _TRUNCATE, "F%u", vk - 0x70 + 1);
		return;
	}
	_snprintf_s(buffer, bufferSize, _TRUNCATE, "K%u", vk);
}
