#ifndef UI_SECTIONS_H
#define UI_SECTIONS_H

#include "uiTypes.h"

void uiRebuildItems(UiState* state);

void uiBuildTitleBar(UiState* state);
void uiBuildSearchBar(UiState* state);
void uiBuildFilterTabs(UiState* state);
void uiBuildEntriesList(UiState* state);
void uiBuildFooter(UiState* state);

void uiInputAnimate(UiState* state, float dt);
void uiInputUpdate(UiState* state);
void uiAppCommitPendingDelete(UiState* state);

#endif /* UI_SECTIONS_H */
