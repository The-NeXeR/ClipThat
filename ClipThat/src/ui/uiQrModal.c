#include "uiSections.h"
#include "uiTheme.h"
#include "uiRenderer.h"
#include "qrCode.h"
#include "raylib.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

void uiQrModalComputeRect(const UiState* state, Rectangle* outModal, Rectangle* outCloseBtn, int* outModulePx, int* outCardPx) {
    int winW = (state != NULL && state->windowW > 100) ? state->windowW : UI_DEFAULT_W;
    int winH = (state != NULL && state->windowH > 100) ? state->windowH : UI_DEFAULT_H;
    int qrSize = (state != NULL && state->qrMatrix.size >= 21) ? state->qrMatrix.size : 21;

    int padX = 20;
    int headerH = 38;
    int footerH = 54;
    int maxModalW = winW - 36;
    int maxModalH = winH - 36;
    if (maxModalW < 200) maxModalW = 200;
    if (maxModalH < 200) maxModalH = 200;

    int availQrW = maxModalW - padX * 2;
    int availQrH = maxModalH - headerH - footerH - 12;
    int modulePx = 0;
    int cardPx = 0;
    qrCodeComputeCardLayout(qrSize, availQrW, availQrH, &modulePx, &cardPx);

    int contentW = (cardPx > 240) ? cardPx : 240;
    if (modulePx < 2) {
        contentW = (maxModalW - padX * 2 > 260) ? 260 : (maxModalW - padX * 2);
    }
    int modalW = contentW + padX * 2;
    if (modalW > maxModalW) modalW = maxModalW;

    int qrAreaH = (modulePx >= 2) ? cardPx : 112;
    int modalH = headerH + 8 + qrAreaH + 12 + footerH;
    if (modalH > maxModalH) modalH = maxModalH;

    float mx = floorf(((float)winW - (float)modalW) * 0.5f);
    float my = floorf(((float)winH - (float)modalH) * 0.5f);

    if (outModal != NULL) {
        *outModal = (Rectangle){ mx, my, (float)modalW, (float)modalH };
    }
    if (outCloseBtn != NULL) {
        *outCloseBtn = (Rectangle){ mx + (float)modalW - 34.0f, my + 7.0f, 24.0f, 24.0f };
    }
    if (outModulePx != NULL) { *outModulePx = modulePx; }
    if (outCardPx != NULL) { *outCardPx = cardPx; }
}

bool uiQrModalHandleInput(UiState* state, float mouseX, float mouseY) {
    if (state == NULL || !state->qrModalOpen) { return false; }

    Rectangle modalRect = { 0 };
    Rectangle closeRect = { 0 };
    uiQrModalComputeRect(state, &modalRect, &closeRect, NULL, NULL);

    Vector2 mp = { mouseX, mouseY };
    bool overClose = CheckCollisionPointRec(mp, closeRect);
    bool overModal = CheckCollisionPointRec(mp, modalRect);
    bool dirty = (overClose != state->qrCloseHovered);
    state->qrCloseHovered = overClose;

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (overClose || !overModal) {
            state->qrModalOpen = false;
            state->qrCloseHovered = false;
            state->suppressClicksThisFrame = true;
        }
        return true;
    }
    return dirty;
}

void uiQrModalDraw(const UiState* state, const UiFonts* fonts) {
    if (state == NULL || state->qrModalAnim <= 0.01f) { return; }

    float t = state->qrModalAnim;
    float ease = 1.0f - powf(1.0f - t, 3.0f);

    Color backdrop = { 8, 8, 10, (unsigned char)roundf(198.0f * ease) };
    DrawRectangle(0, 0, state->windowW, state->windowH, backdrop);

    Rectangle modal = { 0 };
    Rectangle closeBtn = { 0 };
    int modulePx = 0;
    int cardPx = 0;
    uiQrModalComputeRect(state, &modal, &closeBtn, &modulePx, &cardPx);

    float slideY = roundf((1.0f - ease) * 10.0f);
    modal.y += slideY;
    closeBtn.y += slideY;

    unsigned char alpha = (unsigned char)roundf(255.0f * ease);
    Color modalBg = { 20, 20, 23, alpha };
    Color modalBrd = { 48, 48, 56, alpha };
    Color headerLine = { 34, 34, 40, alpha };
    Color titleCol = { 160, 160, 172, alpha };
    Color hintCol = { 92, 92, 104, alpha };
    Color closeCol = state->qrCloseHovered ? (Color){ 244, 244, 245, alpha } : (Color){ 138, 138, 148, alpha };
    Color previewCol = { 228, 228, 232, alpha };
    Color metaCol = state->qrMatrix.isDense ? (Color){ 224, 176, 92, alpha } : (Color){ 110, 110, 122, alpha };

    DrawRectangle((int)modal.x, (int)modal.y, (int)modal.width, (int)modal.height, modalBg);
    DrawRectangleLinesEx(modal, 1.0f, modalBrd);
    DrawRectangle((int)modal.x + 1, (int)modal.y + 38, (int)modal.width - 2, 1, headerLine);

    uiRendererDrawTextLine(state, fonts, UI_FONT_LABEL_11, 11.0f, modal.x + 16.0f, modal.y + 13.0f, 120.0f, "QR CODE", titleCol);
    uiRendererDrawTextLine(state, fonts, UI_FONT_LEGEND_10, 10.0f, closeBtn.x - 28.0f, modal.y + 14.0f, 26.0f, "Esc", hintCol);

    if (state->qrCloseHovered) {
        DrawRectangle((int)closeBtn.x, (int)closeBtn.y, (int)closeBtn.width, (int)closeBtn.height, (Color){ 36, 36, 44, alpha });
    }
    float cx = roundf(closeBtn.x + closeBtn.width * 0.5f);
    float cy = roundf(closeBtn.y + closeBtn.height * 0.5f);
    DrawLineEx((Vector2){ cx - 4.0f, cy - 4.0f }, (Vector2){ cx + 4.0f, cy + 4.0f }, 1.4f, closeCol);
    DrawLineEx((Vector2){ cx + 4.0f, cy - 4.0f }, (Vector2){ cx - 4.0f, cy + 4.0f }, 1.4f, closeCol);

    float qrAreaTop = modal.y + 46.0f;
    float qrAreaH = modal.height - 46.0f - 60.0f;

    if (modulePx >= 2 && cardPx > 0 && state->qrMatrix.size >= 21) {
        int qx = (int)roundf(modal.x + (modal.width - (float)cardPx) * 0.5f);
        int qy = (int)roundf(qrAreaTop + (qrAreaH - (float)cardPx) * 0.5f);
        if (qy < (int)qrAreaTop) qy = (int)qrAreaTop;

        Color white = { 255, 255, 255, alpha };
        Color dark = { 17, 17, 19, alpha };
        DrawRectangle(qx, qy, cardPx, cardPx, white);

        int originX = qx + 4 * modulePx;
        int originY = qy + 4 * modulePx;
        int qrSize = state->qrMatrix.size;
        for (int my = 0; my < qrSize; my++) {
            int runStart = -1;
            for (int mx = 0; mx <= qrSize; mx++) {
                bool on = (mx < qrSize) && qrCodeGetModule(&state->qrMatrix, mx, my);
                if (on && runStart < 0) {
                    runStart = mx;
                }
                else if (!on && runStart >= 0) {
                    int runLen = mx - runStart;
                    DrawRectangle(
                        originX + runStart * modulePx,
                        originY + my * modulePx,
                        runLen * modulePx,
                        modulePx,
                        dark
                    );
                    runStart = -1;
                }
            }
        }
    }
    else {
        float msgY = floorf(qrAreaTop + qrAreaH * 0.5f - 10.0f);
        uiRendererDrawTextLine(
            state, fonts, UI_FONT_META_12, 12.0f,
            modal.x + 18.0f, msgY, modal.width - 36.0f,
            "Resize window larger for this dense QR",
            (Color){ 224, 176, 92, alpha }
        );
    }

    float textMaxW = modal.width - 32.0f;
    float previewY = modal.y + modal.height - 46.0f;
    float metaY = modal.y + modal.height - 26.0f;

    uiRendererDrawTextLine(state, fonts, UI_FONT_META_12, 12.0f, modal.x + 16.0f, previewY, textMaxW, state->qrPreviewText, previewCol);
    uiRendererDrawTextLine(state, fonts, UI_FONT_LEGEND_10, 10.0f, modal.x + 16.0f, metaY, textMaxW, state->qrMetaText, metaCol);
}
