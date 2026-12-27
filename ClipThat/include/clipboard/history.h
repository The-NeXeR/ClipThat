#ifndef HISTORY_H
#define HISTORY_H

#include <stdbool.h>
#include "clipboard.h"

ClipboardEntry* historyAdd(ClipboardEntry** head, const wchar_t* text);
void historyLimit(ClipboardEntry** head, size_t maxCount);
void historyClear(ClipboardEntry** head);

void historyClearUnpinned(ClipboardEntry** head);
bool historySetPinned(ClipboardEntry** head, const wchar_t* text, bool pinned);
bool historyRemove(ClipboardEntry** head, const wchar_t* text);
bool historyMatchesQuery(const wchar_t* text, const wchar_t* query);

#endif // !HISTORY_H
