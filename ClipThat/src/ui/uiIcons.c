#include "uiIcons.h"
#include <math.h>

static Vector2 pt(Rectangle r, float vx, float vy) {
    return (Vector2){
        r.x + (vx / 24.0f) * r.width,
        r.y + (vy / 24.0f) * r.height
    };
}

static void seg(Rectangle r, float x1, float y1, float x2, float y2, float thick, Color col) {
    DrawLineEx(pt(r, x1, y1), pt(r, x2, y2), thick, col);
}

void uiDrawSearchIconAnimated(Rectangle bounds, Color color, float animT) {
    if (animT < 0.0f) animT = 0.0f;
    if (animT > 1.0f) animT = 1.0f;

    float scale = 1.0f + 0.14f * animT;
    float cx = bounds.x + bounds.width * 0.5f;
    float cy = bounds.y + bounds.height * 0.5f;
    float w = bounds.width * scale;
    float h = bounds.height * scale;
    Rectangle sb = { cx - w * 0.5f, cy - h * 0.5f, w, h };

    float angle = -0.26f * animT;
    float cs = cosf(angle);
    float sn = sinf(angle);
    float t = fmaxf(1.3f, fminf(1.9f, sb.width * 0.088f));

    Vector2 lensOffset = {
        (10.5f - 12.0f) / 24.0f * w,
        (10.5f - 12.0f) / 24.0f * h
    };
    Vector2 lensC = {
        cx + lensOffset.x * cs - lensOffset.y * sn,
        cy + lensOffset.x * sn + lensOffset.y * cs
    };
    float rad = (7.0f / 24.0f) * sb.width;
    DrawRing(lensC, rad - t * 0.52f, rad + t * 0.52f, 0.0f, 360.0f, 32, color);

    Vector2 h1Raw = { (15.8f - 12.0f) / 24.0f * w, (15.8f - 12.0f) / 24.0f * h };
    Vector2 h2Raw = { (20.4f - 12.0f) / 24.0f * w, (20.4f - 12.0f) / 24.0f * h };
    Vector2 h1 = { cx + h1Raw.x * cs - h1Raw.y * sn, cy + h1Raw.x * sn + h1Raw.y * cs };
    Vector2 h2 = { cx + h2Raw.x * cs - h2Raw.y * sn, cy + h2Raw.x * sn + h2Raw.y * cs };
    DrawLineEx(h1, h2, t, color);
}

void uiDrawIcon(UiIconType icon, Rectangle b, Color col) {
    float t = b.width * 0.085f;
    if (t < 1.15f) t = 1.15f;
    if (t > 1.85f) t = 1.85f;

    switch (icon) {
    case UI_ICON_SEARCH:
        uiDrawSearchIconAnimated(b, col, 0.0f);
        break;

    case UI_ICON_PIN:
        seg(b, 8.0f, 4.5f, 16.0f, 4.5f, t, col);
        seg(b, 9.5f, 4.5f, 9.5f, 10.5f, t, col);
        seg(b, 14.5f, 4.5f, 14.5f, 10.5f, t, col);
        seg(b, 9.5f, 10.5f, 6.8f, 14.5f, t, col);
        seg(b, 14.5f, 10.5f, 17.2f, 14.5f, t, col);
        seg(b, 6.8f, 14.5f, 17.2f, 14.5f, t, col);
        seg(b, 12.0f, 14.5f, 12.0f, 21.0f, t, col);
        break;

    case UI_ICON_QR: {
        float st = fmaxf(1.1f, fminf(1.5f, b.width * 0.085f));
        float q = (6.8f / 24.0f) * b.width;
        Vector2 tl = pt(b, 3.8f, 3.8f);
        Vector2 tr = pt(b, 13.4f, 3.8f);
        Vector2 bl = pt(b, 3.8f, 13.4f);
        DrawRectangleLinesEx((Rectangle){ tl.x, tl.y, q, q }, st, col);
        DrawRectangleLinesEx((Rectangle){ tr.x, tr.y, q, q }, st, col);
        DrawRectangleLinesEx((Rectangle){ bl.x, bl.y, q, q }, st, col);
        float d = fmaxf(1.6f, (2.2f / 24.0f) * b.width);
        Vector2 d1 = pt(b, 6.1f, 6.1f);
        Vector2 d2 = pt(b, 15.7f, 6.1f);
        Vector2 d3 = pt(b, 6.1f, 15.7f);
        DrawRectangleRec((Rectangle){ d1.x, d1.y, d, d }, col);
        DrawRectangleRec((Rectangle){ d2.x, d2.y, d, d }, col);
        DrawRectangleRec((Rectangle){ d3.x, d3.y, d, d }, col);
        seg(b, 14.0f, 14.0f, 14.0f, 17.4f, st, col);
        seg(b, 14.0f, 20.0f, 17.4f, 20.0f, st, col);
        seg(b, 17.2f, 14.0f, 20.2f, 14.0f, st, col);
        seg(b, 20.0f, 16.8f, 20.0f, 20.2f, st, col);
        break;
    }

    case UI_ICON_TRASH:
        seg(b, 4.0f, 6.5f, 20.0f, 6.5f, t, col);
        seg(b, 9.0f, 6.5f, 9.0f, 4.0f, t, col);
        seg(b, 9.0f, 4.0f, 15.0f, 4.0f, t, col);
        seg(b, 15.0f, 4.0f, 15.0f, 6.5f, t, col);
        seg(b, 6.2f, 6.5f, 7.2f, 20.0f, t, col);
        seg(b, 17.8f, 6.5f, 16.8f, 20.0f, t, col);
        seg(b, 7.2f, 20.0f, 16.8f, 20.0f, t, col);
        break;

    case UI_ICON_TACK_CORNER:
        seg(b, 15.5f, 4.0f, 20.0f, 8.5f, 1.2f, col);
        seg(b, 14.0f, 7.0f, 17.0f, 10.0f, 1.2f, col);
        seg(b, 14.5f, 9.5f, 6.0f, 18.0f, 1.2f, col);
        seg(b, 10.5f, 8.5f, 15.5f, 13.5f, 1.2f, col);
        break;

    case UI_ICON_KEY_ENTER:
        seg(b, 18.5f, 5.0f, 18.5f, 13.0f, t, col);
        seg(b, 18.5f, 13.0f, 5.5f, 13.0f, t, col);
        seg(b, 9.5f, 9.0f, 5.5f, 13.0f, t, col);
        seg(b, 9.5f, 17.0f, 5.5f, 13.0f, t, col);
        break;

    case UI_ICON_KEY_SHIFT: {
        float st = (b.width < 13.0f) ? 1.15f : t;
        seg(b, 12.0f, 4.0f, 4.5f, 12.5f, st, col);
        seg(b, 12.0f, 4.0f, 19.5f, 12.5f, st, col);
        seg(b, 4.5f, 12.5f, 9.0f, 12.5f, st, col);
        seg(b, 15.0f, 12.5f, 19.5f, 12.5f, st, col);
        seg(b, 9.0f, 12.5f, 9.0f, 20.0f, st, col);
        seg(b, 15.0f, 12.5f, 15.0f, 20.0f, st, col);
        seg(b, 9.0f, 20.0f, 15.0f, 20.0f, st, col);
        break;
    }
    case UI_ICON_KEY_CTRL:
        seg(b, 5.0f, 15.5f, 12.0f, 7.5f, t, col);
        seg(b, 12.0f, 7.5f, 19.0f, 15.5f, t, col);
        break;

    case UI_ICON_KEY_ALT:
        seg(b, 3.0f, 7.0f, 9.0f, 7.0f, t, col);
        seg(b, 9.0f, 7.0f, 15.0f, 17.0f, t, col);
        seg(b, 15.0f, 17.0f, 21.0f, 17.0f, t, col);
        seg(b, 15.0f, 7.0f, 21.0f, 7.0f, t, col);
        break;

    case UI_ICON_KEY_WIN: {
        float w = (6.8f / 24.0f) * b.width;
        Vector2 p1 = pt(b, 4.5f, 4.5f);
        Vector2 p2 = pt(b, 12.8f, 4.5f);
        Vector2 p3 = pt(b, 4.5f, 12.8f);
        Vector2 p4 = pt(b, 12.8f, 12.8f);
        DrawRectangleLinesEx((Rectangle){ p1.x, p1.y, w, w }, 1.1f, col);
        DrawRectangleLinesEx((Rectangle){ p2.x, p2.y, w, w }, 1.1f, col);
        DrawRectangleLinesEx((Rectangle){ p3.x, p3.y, w, w }, 1.1f, col);
        DrawRectangleLinesEx((Rectangle){ p4.x, p4.y, w, w }, 1.1f, col);
        break;
    }
    case UI_ICON_KEY_DELETE:
        seg(b, 9.0f, 5.5f, 21.0f, 5.5f, t, col);
        seg(b, 21.0f, 5.5f, 21.0f, 18.5f, t, col);
        seg(b, 9.0f, 18.5f, 21.0f, 18.5f, t, col);
        seg(b, 9.0f, 5.5f, 3.5f, 12.0f, t, col);
        seg(b, 9.0f, 18.5f, 3.5f, 12.0f, t, col);
        seg(b, 12.8f, 9.5f, 17.2f, 14.5f, t, col);
        seg(b, 17.2f, 9.5f, 12.8f, 14.5f, t, col);
        break;
    }
}
