#ifndef SESSION_H
#define SESSION_H 


#include "clipboard.h"
#include <stdbool.h>

bool sessionInit(ClipboardEntry** head);
bool sessionLoadAll(ClipboardEntry** head, int maxCount);
bool sessionTouch(const wchar_t* text, size_t maxDbCount);
bool sessionSearch(const wchar_t* query, int maxResults, ClipboardEntry** results);
bool sessionSetPinned(const wchar_t* text, bool pinned);
bool sessionDelete(const wchar_t* text);
int sessionCount(void);
void sessionShutdown(void);
bool sessionFlush(void);


#endif // !SESSION_H
