#include "history.h"
#include <stdlib.h>
#include <wchar.h>
#include <wctype.h>
#include <time.h>

static wchar_t normalizeChar(wchar_t c) {
	if (c == L'\r' || c == L'\n' || c == L'\t') { return L' '; }
	return c;
}

bool historyMatchesQuery(const wchar_t* text, const wchar_t* query) {
	if (query == NULL || query[0] == L'\0') { return true; }
	if (text == NULL) { return false; }
	size_t queryLength = wcslen(query);
	for (size_t start = 0; text[start] != L'\0'; start++) {
		size_t i = 0;
		while (i < queryLength) {
			wchar_t textChar = normalizeChar(text[start + i]);
			wchar_t queryChar = normalizeChar(query[i]);
			if (textChar == L'\0' || towlower(textChar) != towlower(queryChar)) { break; }
			i++;
		}
		if (i == queryLength) { return true; }
	}
	return false;
}

static wchar_t* dupString(const wchar_t* source)
{
	if (source == NULL)
		return NULL;
	size_t length = wcslen(source);
	wchar_t* copy = malloc((length + 1) * sizeof(*copy));
	if (copy == NULL)
		return NULL;
	wcscpy_s(copy, length + 1, source);
	return copy;
}
static void deleteEntry(ClipboardEntry* entry) {
	if (entry != NULL) {
		free(entry->text);
		entry->text = NULL;
		free(entry);
	}
}

void historyClear(ClipboardEntry** head) {
	if (head == NULL || *head == NULL) { return; }
	ClipboardEntry* current = *head;
	while (current != NULL) {
		ClipboardEntry* next = current->next;
		deleteEntry(current);
		current = next;
	}
	*head = NULL;
}

static ClipboardEntry* historyDetachDuplicate(ClipboardEntry** head, const wchar_t* text) {
	if (head == NULL || *head == NULL || text == NULL || *text == L'\0') { return NULL; }
	ClipboardEntry* previous = NULL;
	ClipboardEntry* current = *head;
	while (current != NULL) {
		if (wcscmp(current->text, text) == 0) {
			if (previous == NULL) {
				*head = current->next;
			}
			else {
				previous->next = current->next;
			}
			current->next = NULL;
			return current;
		}
		previous = current;
		current = current->next;
	}
	return NULL;
}

// Enforce one invariant everywhere: all pinned entries stay at the front
// (ordered by lastUsed DESC), followed by unpinned entries (ordered by lastUsed DESC).
// This keeps RAM order aligned with SQLite's `ORDER BY pinned DESC, lastUsed DESC, id DESC`.
static void historyInsertOrdered(ClipboardEntry** head, ClipboardEntry* entry) {
	if (head == NULL || entry == NULL) { return; }
	ClipboardEntry* pre = NULL;
	ClipboardEntry* curr = *head;

	while (curr != NULL) {
		if (entry->pinned) {
			if (!curr->pinned || curr->lastUsed <= entry->lastUsed) { break; }
		}
		else {
			if (!curr->pinned && curr->lastUsed <= entry->lastUsed) { break; }
		}
		pre = curr;
		curr = curr->next;
	}
	entry->next = curr;
	if (pre == NULL) { *head = entry; }
	else { pre->next = entry; }
}

ClipboardEntry* historyAdd(ClipboardEntry** head, const wchar_t* text) {
	if (head == NULL || text == NULL || *text == L'\0') { return NULL; }
	ClipboardEntry* exist = historyDetachDuplicate(head, text);
	if (exist != NULL) {
		// Re-copying or re-pasting a pinned item updates its MRU timestamp
		// and promotes it within the pinned block without unpinning it.
		exist->lastUsed = (long long)time(NULL);
		historyInsertOrdered(head, exist);
		return exist;
	}
	ClipboardEntry* entry = calloc(1, sizeof(*entry));
	if (entry == NULL) { return NULL; }
	entry->text = dupString(text);
	if (entry->text == NULL) {
		free(entry);
		return NULL;
	}
	entry->firstCopied = (long long)time(NULL);
	entry->lastUsed = entry->firstCopied;
	entry->length = wcslen(entry->text);
	entry->pinned = false;
	historyInsertOrdered(head, entry);
	return entry;
}

bool historySetPinned(ClipboardEntry** head, const wchar_t* text, bool pinned) {
	if (head == NULL || *head == NULL || text == NULL || *text == L'\0') { return false; }
	ClipboardEntry* entry = historyDetachDuplicate(head, text);
	if (entry == NULL) { return false; }
	entry->pinned = pinned;
	historyInsertOrdered(head, entry);
	return true;
}

bool historyRemove(ClipboardEntry** head, const wchar_t* text) {
	if (head == NULL || *head == NULL || text == NULL || *text == L'\0') { return false; }
	ClipboardEntry* entry = historyDetachDuplicate(head, text);
	if (entry == NULL) { return false; }
	deleteEntry(entry);
	return true;
}

void historyLimit(ClipboardEntry** head, size_t maxCount) {
	if (head == NULL || *head == NULL || maxCount == 0) { return; }
	ClipboardEntry* previous = NULL;
	ClipboardEntry* current = *head;
	size_t unpinnedCount = 0;
	while (current != NULL) {
		ClipboardEntry* next = current->next;
		if (!current->pinned) {
			unpinnedCount++;
			if (unpinnedCount > maxCount) {
				if (previous == NULL) { *head = next; }
				else { previous->next = next; }
				deleteEntry(current);
				current = next;
				continue;
			}
		}
		previous = current;
		current = next;
	}
}

void historyClearUnpinned(ClipboardEntry** head) {
	if (head == NULL || *head == NULL) { return; }
	ClipboardEntry* previous = NULL;
	ClipboardEntry* current = *head;
	while (current != NULL) {
		ClipboardEntry* next = current->next;
		if (!current->pinned) {
			if (previous == NULL) { *head = next; }
			else { previous->next = next; }
			deleteEntry(current);
		}
		else { previous = current; }
		current = next;
	}
}

