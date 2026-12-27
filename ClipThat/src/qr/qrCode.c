#include "qrCode.h"
#include "qrcodegen.h"
#include <stdlib.h>
#include <string.h>

typedef struct QrCacheEntry {
    bool used;
    uint64_t hash;
    uint64_t lastUsedTick;
    size_t payloadLen;
    char* payload;
    QrCodeMatrix matrix;
} QrCacheEntry;

static QrCacheEntry gQrCache[QR_CACHE_CAP] = { 0 };
static uint64_t gQrCacheTick = 0;

static uint64_t qrFnv1a64(const char* data, size_t len) {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint64_t)(unsigned char)data[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static bool hasNonAsciiBytes(const char* data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if ((unsigned char)data[i] >= 0x80u) {
            return true;
        }
    }
    return false;
}

bool qrCodeGenerateUtf8(const char* utf8Text, size_t utf8Len, QrCodeMatrix* outMatrix) {
    if (utf8Text == NULL || utf8Len == 0 || utf8Len > QR_MAX_UTF8_BYTES || outMatrix == NULL) {
        return false;
    }
    if (qrcodegen_BUFFER_LEN_MAX > QR_MATRIX_BUF_MAX) {
        return false;
    }

    memset(outMatrix, 0, sizeof(*outMatrix));

    bool nonAscii = hasNonAsciiBytes(utf8Text, utf8Len);
    QrEccTier tier = QR_TIER_SHORT;
    enum qrcodegen_Ecc ecl = qrcodegen_Ecc_MEDIUM;
    if (utf8Len <= 120u) {
        tier = QR_TIER_SHORT;
        ecl = qrcodegen_Ecc_MEDIUM;
    }
    else if (utf8Len <= 600u) {
        tier = QR_TIER_MEDIUM;
        ecl = qrcodegen_Ecc_LOW;
    }
    else {
        tier = QR_TIER_DENSE;
        ecl = qrcodegen_Ecc_LOW;
    }

    uint8_t* tempBuf = malloc((size_t)qrcodegen_BUFFER_LEN_MAX);
    uint8_t* segDataBuf = NULL;
    char* nullTerm = NULL;
    bool ok = false;

    if (tempBuf == NULL) {
        goto cleanup;
    }

    if (!nonAscii) {
        nullTerm = malloc(utf8Len + 1u);
        if (nullTerm == NULL) {
            goto cleanup;
        }
        memcpy(nullTerm, utf8Text, utf8Len);
        nullTerm[utf8Len] = '\0';

        ok = qrcodegen_encodeText(
            nullTerm,
            tempBuf,
            outMatrix->modules,
            ecl,
            qrcodegen_VERSION_MIN,
            qrcodegen_VERSION_MAX,
            qrcodegen_Mask_AUTO,
            true
        );
        if (!ok && ecl != qrcodegen_Ecc_LOW) {
            ecl = qrcodegen_Ecc_LOW;
            ok = qrcodegen_encodeText(
                nullTerm,
                tempBuf,
                outMatrix->modules,
                ecl,
                qrcodegen_VERSION_MIN,
                qrcodegen_VERSION_MAX,
                qrcodegen_Mask_AUTO,
                true
            );
        }
    }
    else {
        segDataBuf = malloc(utf8Len);
        if (segDataBuf == NULL) {
            goto cleanup;
        }
        uint8_t eciBuf[3] = { 0 };
        struct qrcodegen_Segment segs[2];
        segs[0] = qrcodegen_makeEci(26, eciBuf);
        segs[1] = qrcodegen_makeBytes((const uint8_t*)utf8Text, utf8Len, segDataBuf);

        ok = qrcodegen_encodeSegmentsAdvanced(
            segs,
            2,
            ecl,
            qrcodegen_VERSION_MIN,
            qrcodegen_VERSION_MAX,
            qrcodegen_Mask_AUTO,
            true,
            tempBuf,
            outMatrix->modules
        );
        if (!ok && ecl != qrcodegen_Ecc_LOW) {
            ecl = qrcodegen_Ecc_LOW;
            ok = qrcodegen_encodeSegmentsAdvanced(
                segs,
                2,
                ecl,
                qrcodegen_VERSION_MIN,
                qrcodegen_VERSION_MAX,
                qrcodegen_Mask_AUTO,
                true,
                tempBuf,
                outMatrix->modules
            );
        }
    }

    if (ok) {
        int sz = qrcodegen_getSize(outMatrix->modules);
        outMatrix->size = sz;
        outMatrix->version = (sz - 17) / 4;
        outMatrix->utf8Bytes = (int)utf8Len;
        outMatrix->hasNonAscii = nonAscii;
        outMatrix->isDense = (utf8Len > QR_DENSE_WARNING_BYTES);
        outMatrix->tier = tier;
    }

cleanup:
    free(nullTerm);
    free(segDataBuf);
    free(tempBuf);
    return ok;
}

bool qrCodeGetOrGenerateUtf8(const char* utf8Text, size_t utf8Len, QrCodeMatrix* outMatrix) {
    if (utf8Text == NULL || utf8Len == 0 || utf8Len > QR_MAX_UTF8_BYTES || outMatrix == NULL) {
        return false;
    }

    uint64_t hash = qrFnv1a64(utf8Text, utf8Len);
    for (int i = 0; i < QR_CACHE_CAP; i++) {
        QrCacheEntry* e = &gQrCache[i];
        if (e->used && e->hash == hash && e->payloadLen == utf8Len &&
            e->payload != NULL && memcmp(e->payload, utf8Text, utf8Len) == 0) {
            e->lastUsedTick = ++gQrCacheTick;
            *outMatrix = e->matrix;
            return true;
        }
    }

    QrCodeMatrix generated;
    if (!qrCodeGenerateUtf8(utf8Text, utf8Len, &generated)) {
        return false;
    }

    int slot = -1;
    uint64_t oldestTick = UINT64_MAX;
    for (int i = 0; i < QR_CACHE_CAP; i++) {
        if (!gQrCache[i].used) {
            slot = i;
            break;
        }
        if (gQrCache[i].lastUsedTick < oldestTick) {
            oldestTick = gQrCache[i].lastUsedTick;
            slot = i;
        }
    }

    if (slot >= 0) {
        char* payloadCopy = malloc(utf8Len);
        if (payloadCopy != NULL) {
            memcpy(payloadCopy, utf8Text, utf8Len);
            free(gQrCache[slot].payload);
            gQrCache[slot].used = true;
            gQrCache[slot].hash = hash;
            gQrCache[slot].lastUsedTick = ++gQrCacheTick;
            gQrCache[slot].payloadLen = utf8Len;
            gQrCache[slot].payload = payloadCopy;
            gQrCache[slot].matrix = generated;
        }
    }

    *outMatrix = generated;
    return true;
}

void qrCodeCacheClear(void) {
    for (int i = 0; i < QR_CACHE_CAP; i++) {
        free(gQrCache[i].payload);
        gQrCache[i].payload = NULL;
        gQrCache[i].payloadLen = 0;
        gQrCache[i].hash = 0;
        gQrCache[i].lastUsedTick = 0;
        gQrCache[i].used = false;
    }
    gQrCacheTick = 0;
}

int qrCodeCacheCount(void) {
    int count = 0;
    for (int i = 0; i < QR_CACHE_CAP; i++) {
        if (gQrCache[i].used) {
            count++;
        }
    }
    return count;
}

bool qrCodeGetModule(const QrCodeMatrix* matrix, int x, int y) {
    if (matrix == NULL || matrix->size <= 0) { return false; }
    if (x < 0 || y < 0 || x >= matrix->size || y >= matrix->size) { return false; }
    return qrcodegen_getModule(matrix->modules, x, y);
}

int qrCodeComputeCardLayout(int qrSize, int availW, int availH, int* outModulePx, int* outCardPx) {
    if (outModulePx != NULL) { *outModulePx = 0; }
    if (outCardPx != NULL) { *outCardPx = 0; }
    if (qrSize < 21 || availW < 32 || availH < 32) {
        return 0;
    }

    int totalModules = qrSize + 8;
    int maxAvail = (availW < availH) ? availW : availH;
    int targetPx = maxAvail;
    if (qrSize <= 33) {
        targetPx = 224;
    }
    else if (qrSize <= 57) {
        targetPx = 296;
    }
    if (targetPx > maxAvail) {
        targetPx = maxAvail;
    }

    int modulePx = targetPx / totalModules;
    if (modulePx < 2) {
        modulePx = maxAvail / totalModules;
    }

    if (outModulePx != NULL) { *outModulePx = modulePx; }
    if (outCardPx != NULL) { *outCardPx = (modulePx > 0) ? (modulePx * totalModules) : 0; }
    return modulePx;
}
