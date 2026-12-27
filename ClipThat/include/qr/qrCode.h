#ifndef CLIPTHAT_QRCODE_H
#define CLIPTHAT_QRCODE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define QR_MAX_UTF8_BYTES      2953
#define QR_DENSE_WARNING_BYTES 900
#define QR_CACHE_CAP           16
#define QR_MATRIX_BUF_MAX      4096

typedef enum QrEccTier {
    QR_TIER_SHORT = 0,
    QR_TIER_MEDIUM,
    QR_TIER_DENSE
} QrEccTier;

typedef struct QrCodeMatrix {
    int size;
    int version;
    int utf8Bytes;
    bool hasNonAscii;
    bool isDense;
    QrEccTier tier;
    uint8_t modules[QR_MATRIX_BUF_MAX];
} QrCodeMatrix;

bool qrCodeGenerateUtf8(const char* utf8Text, size_t utf8Len, QrCodeMatrix* outMatrix);
bool qrCodeGetOrGenerateUtf8(const char* utf8Text, size_t utf8Len, QrCodeMatrix* outMatrix);
void qrCodeCacheClear(void);
int  qrCodeCacheCount(void);
bool qrCodeGetModule(const QrCodeMatrix* matrix, int x, int y);
int  qrCodeComputeCardLayout(int qrSize, int availW, int availH, int* outModulePx, int* outCardPx);

#endif
