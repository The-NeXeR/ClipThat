#ifndef UI_SECTIONS_H
#define UI_SECTIONS_H

#include "uiTypes.h"
#include "raylib.h"

void uiRebuildItems(UiState* state);

void uiBuildTitleBar(UiState* state);
void uiBuildSearchBar(UiState* state);
void uiBuildFilterTabs(UiState* state);
void uiBuildEntriesList(UiState* state);
void uiBuildFooter(UiState* state);

void uiQrModalComputeRect(const UiState* state, Rectangle* outModal, Rectangle* outCloseBtn, int* outModulePx, int* outCardPx);
bool uiQrModalHandleInput(UiState* state, float mouseX, float mouseY);

void uiInputAnimate(UiState* state, float dt);
bool uiInputUpdate(UiState* state, float dt);
bool uiInputHasFastAnimations(const UiState* state);
void uiAppCommitPendingDelete(UiState* state);

#endif
