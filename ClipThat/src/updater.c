#include "updater.h"
#include "version.h"
#include <windows.h>
#include <winhttp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define UPDATER_MAX_JSON_BYTES     (512u * 1024u)
#define UPDATER_MAX_BINARY_BYTES   (128u * 1024u * 1024u)
#define UPDATER_MIN_PE_BYTES       (64u * 1024u)
#define UPDATER_CHUNK_BYTES        (64u * 1024u)

static bool isAsciiDigit(char c) {
    return c >= '0' && c <= '9';
}

static char asciiLower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

static bool endsWithIgnoreCase(const char* str, const char* suffix) {
    if (str == NULL || suffix == NULL) { return false; }
    size_t slen = strlen(str);
    size_t suflen = strlen(suffix);
    if (slen < suflen) { return false; }
    return _stricmp(str + slen - suflen, suffix) == 0;
}

static bool equalIgnoreCaseN(const char* a, const char* b, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (asciiLower(a[i]) != asciiLower(b[i])) { return false; }
    }
    return true;
}

static bool parseUintSegment(const char** cursor, int* outNum) {
    const char* p = *cursor;
    if (!isAsciiDigit(*p)) { return false; }
    long val = 0;
    while (isAsciiDigit(*p)) {
        val = val * 10 + (*p - '0');
        if (val > 99999) { return false; }
        p++;
    }
    *outNum = (int)val;
    *cursor = p;
    return true;
}

bool updaterParseVersion(const char* text, UpdaterVersion* outVer) {
    if (text == NULL || outVer == NULL) { return false; }
    for (const char* p = text; *p != '\0'; p++) {
        if (!isAsciiDigit(*p)) { continue; }
        if (p > text && isAsciiDigit(p[-1])) { continue; }
        const char* cur = p;
        int maj = 0, min = 0, pat = 0;
        if (!parseUintSegment(&cur, &maj)) { continue; }
        if (*cur != '.') { continue; }
        cur++;
        if (!parseUintSegment(&cur, &min)) { continue; }
        if (*cur == '.' && isAsciiDigit(cur[1])) {
            cur++;
            if (!parseUintSegment(&cur, &pat)) { continue; }
        }
        outVer->major = maj;
        outVer->minor = min;
        outVer->patch = pat;
        return true;
    }
    return false;
}

int updaterCompareVersion(UpdaterVersion a, UpdaterVersion b) {
    if (a.major != b.major) { return (a.major > b.major) ? 1 : -1; }
    if (a.minor != b.minor) { return (a.minor > b.minor) ? 1 : -1; }
    if (a.patch != b.patch) { return (a.patch > b.patch) ? 1 : -1; }
    return 0;
}

static bool hostMatchesDomainOrSubdomain(const char* host, size_t hostLen, const char* domain) {
    size_t domLen = strlen(domain);
    if (hostLen == domLen) {
        return equalIgnoreCaseN(host, domain, domLen);
    }
    if (hostLen > domLen + 1) {
        size_t prefixLen = hostLen - domLen;
        return host[prefixLen - 1] == '.' && equalIgnoreCaseN(host + prefixLen, domain, domLen);
    }
    return false;
}

bool updaterIsTrustedUrl(const char* url) {
    if (url == NULL) { return false; }
    const char* httpsPrefix = "https://";
    size_t prefixLen = strlen(httpsPrefix);
    if (!equalIgnoreCaseN(url, httpsPrefix, prefixLen)) { return false; }

    const char* hostStart = url + prefixLen;
    if (*hostStart == '\0' || *hostStart == '/' || *hostStart == ':') { return false; }

    const char* hostEnd = hostStart;
    while (*hostEnd != '\0' && *hostEnd != '/' && *hostEnd != '?' && *hostEnd != '#' && *hostEnd != ':') {
        if (*hostEnd == '@') { return false; }
        hostEnd++;
    }
    if (*hostEnd == ':') {
        if (strncmp(hostEnd, ":443", 4) != 0) { return false; }
        char afterPort = hostEnd[4];
        if (afterPort != '\0' && afterPort != '/' && afterPort != '?' && afterPort != '#') { return false; }
    }

    size_t hostLen = (size_t)(hostEnd - hostStart);
    if (hostLen == 0 || hostLen > 253) { return false; }

    return hostMatchesDomainOrSubdomain(hostStart, hostLen, "github.com") ||
           hostMatchesDomainOrSubdomain(hostStart, hostLen, "githubusercontent.com");
}

/* -------------------------------------------------------------------------
 * Minimal nesting-aware JSON cursor for GitHub Releases API payloads
 * ------------------------------------------------------------------------- */
typedef struct JsonCursor {
    const char* p;
    const char* end;
} JsonCursor;

static void jsonSkipWs(JsonCursor* c) {
    while (c->p < c->end) {
        char ch = *c->p;
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            c->p++;
        }
        else {
            break;
        }
    }
}

static bool jsonReadString(JsonCursor* c, char* outBuf, size_t outSize, bool* outTruncated) {
    jsonSkipWs(c);
    if (c->p >= c->end || *c->p != '"') { return false; }
    c->p++;
    size_t written = 0;
    bool truncated = false;

    while (c->p < c->end) {
        unsigned char ch = (unsigned char)*c->p++;
        if (ch == '"') {
            if (outBuf != NULL && outSize > 0) { outBuf[written] = '\0'; }
            if (outTruncated != NULL) { *outTruncated = truncated; }
            return true;
        }
        if (ch == '\\') {
            if (c->p >= c->end) { return false; }
            char esc = *c->p++;
            char decoded = esc;
            switch (esc) {
            case '"':  decoded = '"'; break;
            case '\\': decoded = '\\'; break;
            case '/':  decoded = '/'; break;
            case 'b':  decoded = '\b'; break;
            case 'f':  decoded = '\f'; break;
            case 'n':  decoded = '\n'; break;
            case 'r':  decoded = '\r'; break;
            case 't':  decoded = '\t'; break;
            case 'u':
                for (int i = 0; i < 4 && c->p < c->end; i++) { c->p++; }
                decoded = '?';
                break;
            default:
                decoded = esc;
                break;
            }
            if (outBuf != NULL && outSize > 0) {
                if (written + 1 < outSize) { outBuf[written++] = decoded; }
                else { truncated = true; }
            }
        }
        else {
            if (outBuf != NULL && outSize > 0) {
                if (written + 1 < outSize) { outBuf[written++] = (char)ch; }
                else { truncated = true; }
            }
        }
    }
    return false;
}

static bool jsonSkipValue(JsonCursor* c) {
    jsonSkipWs(c);
    if (c->p >= c->end) { return false; }
    char first = *c->p;
    if (first == '"') {
        return jsonReadString(c, NULL, 0, NULL);
    }
    if (first == '{' || first == '[') {
        int depth = 0;
        while (c->p < c->end) {
            char ch = *c->p;
            if (ch == '"') {
                if (!jsonReadString(c, NULL, 0, NULL)) { return false; }
                continue;
            }
            if (ch == '{' || ch == '[') { depth++; }
            else if (ch == '}' || ch == ']') {
                depth--;
                c->p++;
                if (depth == 0) { return true; }
                continue;
            }
            c->p++;
        }
        return false;
    }
    while (c->p < c->end) {
        char ch = *c->p;
        if (ch == ',' || ch == '}' || ch == ']' || ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            return true;
        }
        c->p++;
    }
    return true;
}

static bool jsonReadBool(JsonCursor* c, bool* outVal) {
    jsonSkipWs(c);
    if ((size_t)(c->end - c->p) >= 4 && strncmp(c->p, "true", 4) == 0) {
        *outVal = true;
        c->p += 4;
        return true;
    }
    if ((size_t)(c->end - c->p) >= 5 && strncmp(c->p, "false", 5) == 0) {
        *outVal = false;
        c->p += 5;
        return true;
    }
    return jsonSkipValue(c);
}

static bool jsonReadSize(JsonCursor* c, size_t* outVal) {
    jsonSkipWs(c);
    if (c->p >= c->end || !isAsciiDigit(*c->p)) {
        return jsonSkipValue(c);
    }
    uint64_t val = 0;
    while (c->p < c->end && isAsciiDigit(*c->p)) {
        uint64_t digit = (uint64_t)(*c->p - '0');
        if (val <= (UINT64_MAX - digit) / 10) {
            val = val * 10 + digit;
        }
        c->p++;
    }
    *outVal = (val > (uint64_t)SIZE_MAX) ? 0 : (size_t)val;
    return true;
}

typedef struct ParsedAsset {
    char name[128];
    char url[512];
    size_t size;
    bool hasName;
    bool hasUrl;
    bool truncated;
} ParsedAsset;

static bool jsonParseAssetObject(JsonCursor* c, ParsedAsset* outAsset) {
    memset(outAsset, 0, sizeof(*outAsset));
    jsonSkipWs(c);
    if (c->p >= c->end || *c->p != '{') { return false; }
    c->p++;

    for (;;) {
        jsonSkipWs(c);
        if (c->p >= c->end) { return false; }
        if (*c->p == '}') { c->p++; return true; }
        if (*c->p == ',') { c->p++; continue; }

        char key[64];
        bool keyTrunc = false;
        if (!jsonReadString(c, key, sizeof(key), &keyTrunc)) { return false; }
        jsonSkipWs(c);
        if (c->p >= c->end || *c->p != ':') { return false; }
        c->p++;
        jsonSkipWs(c);

        if (!keyTrunc && strcmp(key, "name") == 0) {
            bool trunc = false;
            if (!jsonReadString(c, outAsset->name, sizeof(outAsset->name), &trunc)) { return false; }
            outAsset->hasName = !trunc;
            if (trunc) { outAsset->truncated = true; }
        }
        else if (!keyTrunc && strcmp(key, "browser_download_url") == 0) {
            bool trunc = false;
            if (!jsonReadString(c, outAsset->url, sizeof(outAsset->url), &trunc)) { return false; }
            outAsset->hasUrl = !trunc;
            if (trunc) { outAsset->truncated = true; }
        }
        else if (!keyTrunc && strcmp(key, "size") == 0) {
            if (!jsonReadSize(c, &outAsset->size)) { return false; }
        }
        else {
            if (!jsonSkipValue(c)) { return false; }
        }
    }
}

static bool jsonParseAssetsArray(
    JsonCursor* c,
    char* outName, size_t outNameSize,
    char* outUrl, size_t outUrlSize,
    size_t* outAssetSize)
{
    jsonSkipWs(c);
    if (c->p >= c->end || *c->p != '[') { return false; }
    c->p++;

    bool hasBest = false;
    bool bestIsPreferredName = false;

    for (;;) {
        jsonSkipWs(c);
        if (c->p >= c->end) { return false; }
        if (*c->p == ']') { c->p++; return true; }
        if (*c->p == ',') { c->p++; continue; }

        if (*c->p == '{') {
            ParsedAsset asset;
            if (!jsonParseAssetObject(c, &asset)) { return false; }
            if (asset.hasName && asset.hasUrl && !asset.truncated &&
                endsWithIgnoreCase(asset.name, ".exe") &&
                updaterIsTrustedUrl(asset.url)) {
                bool isPreferred = (_stricmp(asset.name, "ClipThat.exe") == 0);
                if (!hasBest || (isPreferred && !bestIsPreferredName)) {
                    _snprintf_s(outName, outNameSize, _TRUNCATE, "%s", asset.name);
                    _snprintf_s(outUrl, outUrlSize, _TRUNCATE, "%s", asset.url);
                    *outAssetSize = asset.size;
                    hasBest = true;
                    bestIsPreferredName = isPreferred;
                }
            }
        }
        else {
            if (!jsonSkipValue(c)) { return false; }
        }
    }
}

bool updaterParseReleaseJson(const char* json, size_t jsonLen, UpdaterReleaseInfo* outInfo) {
    if (json == NULL || jsonLen == 0 || outInfo == NULL) { return false; }
    memset(outInfo, 0, sizeof(*outInfo));

    JsonCursor c = { json, json + jsonLen };
    jsonSkipWs(&c);
    if (c.p >= c.end || *c.p != '{') { return false; }
    c.p++;

    char tagName[128] = { 0 };
    char relName[128] = { 0 };
    bool isDraft = false;
    bool isPrerelease = false;
    char chosenAssetName[128] = { 0 };
    char chosenAssetUrl[512] = { 0 };
    size_t chosenAssetSize = 0;

    for (;;) {
        jsonSkipWs(&c);
        if (c.p >= c.end) { return false; }
        if (*c.p == '}') { c.p++; break; }
        if (*c.p == ',') { c.p++; continue; }

        char key[64];
        bool keyTrunc = false;
        if (!jsonReadString(&c, key, sizeof(key), &keyTrunc)) { return false; }
        jsonSkipWs(&c);
        if (c.p >= c.end || *c.p != ':') { return false; }
        c.p++;
        jsonSkipWs(&c);

        if (!keyTrunc && strcmp(key, "draft") == 0) {
            if (!jsonReadBool(&c, &isDraft)) { return false; }
        }
        else if (!keyTrunc && strcmp(key, "prerelease") == 0) {
            if (!jsonReadBool(&c, &isPrerelease)) { return false; }
        }
        else if (!keyTrunc && strcmp(key, "tag_name") == 0) {
            if (*c.p == '"') {
                if (!jsonReadString(&c, tagName, sizeof(tagName), NULL)) { return false; }
            }
            else if (!jsonSkipValue(&c)) { return false; }
        }
        else if (!keyTrunc && strcmp(key, "name") == 0) {
            if (*c.p == '"') {
                if (!jsonReadString(&c, relName, sizeof(relName), NULL)) { return false; }
            }
            else if (!jsonSkipValue(&c)) { return false; }
        }
        else if (!keyTrunc && strcmp(key, "assets") == 0) {
            if (*c.p == '[') {
                if (!jsonParseAssetsArray(&c,
                        chosenAssetName, sizeof(chosenAssetName),
                        chosenAssetUrl, sizeof(chosenAssetUrl),
                        &chosenAssetSize)) {
                    return false;
                }
            }
            else if (!jsonSkipValue(&c)) { return false; }
        }
        else {
            if (!jsonSkipValue(&c)) { return false; }
        }
    }

    if (isDraft || isPrerelease) { return false; }
    if (chosenAssetUrl[0] == '\0') { return false; }

    UpdaterVersion ver = { 0, 0, 0 };
    if (!updaterParseVersion(tagName, &ver)) {
        if (!updaterParseVersion(relName, &ver)) {
            return false;
        }
    }

    outInfo->version = ver;
    _snprintf_s(outInfo->versionStr, sizeof(outInfo->versionStr), _TRUNCATE,
        "%d.%d.%d", ver.major, ver.minor, ver.patch);
    _snprintf_s(outInfo->assetName, sizeof(outInfo->assetName), _TRUNCATE, "%s", chosenAssetName);
    _snprintf_s(outInfo->downloadUrl, sizeof(outInfo->downloadUrl), _TRUNCATE, "%s", chosenAssetUrl);
    outInfo->assetSize = chosenAssetSize;
    return true;
}

bool updaterValidatePeFile(const wchar_t* filePath, size_t minBytes) {
    if (filePath == NULL || filePath[0] == L'\0') { return false; }
    if (minBytes < 0x44) { minBytes = 0x44; }

    HANDLE hFile = CreateFileW(filePath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) { return false; }

    bool ok = false;
    LARGE_INTEGER fileSizeLi = { 0 };
    if (!GetFileSizeEx(hFile, &fileSizeLi)) { goto cleanup; }
    if (fileSizeLi.QuadPart < (LONGLONG)minBytes || fileSizeLi.QuadPart > (LONGLONG)UPDATER_MAX_BINARY_BYTES) {
        goto cleanup;
    }

    unsigned char dosHeader[64] = { 0 };
    DWORD bytesRead = 0;
    if (!ReadFile(hFile, dosHeader, sizeof(dosHeader), &bytesRead, NULL) || bytesRead != sizeof(dosHeader)) {
        goto cleanup;
    }
    if (dosHeader[0] != 'M' || dosHeader[1] != 'Z') { goto cleanup; }

    uint32_t eLfanew =
        (uint32_t)dosHeader[0x3C] |
        ((uint32_t)dosHeader[0x3D] << 8) |
        ((uint32_t)dosHeader[0x3E] << 16) |
        ((uint32_t)dosHeader[0x3F] << 24);
    if (eLfanew < 0x40u || (uint64_t)eLfanew + 4u > (uint64_t)fileSizeLi.QuadPart) {
        goto cleanup;
    }

    LARGE_INTEGER seekPos;
    seekPos.QuadPart = (LONGLONG)eLfanew;
    if (!SetFilePointerEx(hFile, seekPos, NULL, FILE_BEGIN)) { goto cleanup; }

    unsigned char peSig[4] = { 0 };
    if (!ReadFile(hFile, peSig, sizeof(peSig), &bytesRead, NULL) || bytesRead != sizeof(peSig)) {
        goto cleanup;
    }
    ok = (peSig[0] == 'P' && peSig[1] == 'E' && peSig[2] == 0 && peSig[3] == 0);

cleanup:
    CloseHandle(hFile);
    return ok;
}

bool updaterReplaceBinaryAtomic(
    const wchar_t* currentExePath,
    const wchar_t* newExePath,
    const wchar_t* oldExePath,
    size_t minPeBytes)
{
    if (currentExePath == NULL || newExePath == NULL || oldExePath == NULL) { return false; }
    if (!updaterValidatePeFile(newExePath, minPeBytes)) { return false; }

    DeleteFileW(oldExePath);

    if (!MoveFileExW(currentExePath, oldExePath, MOVEFILE_REPLACE_EXISTING)) {
        return false;
    }
    if (!MoveFileExW(newExePath, currentExePath, MOVEFILE_REPLACE_EXISTING)) {
        MoveFileExW(oldExePath, currentExePath, MOVEFILE_REPLACE_EXISTING);
        return false;
    }
    return true;
}

bool updaterParseUpdatedArg(const char* cmdLine, wchar_t* outVersion, size_t outChars) {
    if (cmdLine == NULL || outVersion == NULL || outChars < 8) { return false; }
    outVersion[0] = L'\0';

    const char* p = cmdLine;
    while (*p != '\0') {
        while (*p == ' ' || *p == '\t') { p++; }
        if (*p == '\0') { break; }

        if (*p == '"') {
            p++;
            while (*p != '\0' && *p != '"') { p++; }
            if (*p == '"') { p++; }
            continue;
        }

        const char* tok = p;
        while (*p != '\0' && *p != ' ' && *p != '\t') { p++; }
        size_t tokLen = (size_t)(p - tok);

        const char* verStr = NULL;
        size_t verLen = 0;

        if (tokLen == 9 && strncmp(tok, "--updated", 9) == 0) {
            const char* q = p;
            while (*q == ' ' || *q == '\t') { q++; }
            if (*q == '"') {
                q++;
                verStr = q;
                while (*q != '\0' && *q != '"') { q++; }
                verLen = (size_t)(q - verStr);
            }
            else if (*q != '\0') {
                verStr = q;
                while (*q != '\0' && *q != ' ' && *q != '\t') { q++; }
                verLen = (size_t)(q - verStr);
            }
        }
        else if (tokLen > 10 && strncmp(tok, "--updated=", 10) == 0) {
            verStr = tok + 10;
            verLen = tokLen - 10;
        }

        if (verStr != NULL && verLen > 0 && verLen < 32) {
            char buf[32];
            memcpy(buf, verStr, verLen);
            buf[verLen] = '\0';
            UpdaterVersion parsed = { 0, 0, 0 };
            if (updaterParseVersion(buf, &parsed)) {
                swprintf_s(outVersion, outChars, L"%d.%d.%d", parsed.major, parsed.minor, parsed.patch);
                return true;
            }
            return false;
        }
    }
    return false;
}

static bool buildSiblingExePaths(wchar_t* exePath, wchar_t* newPath, wchar_t* oldPath) {
    DWORD len = GetModuleFileNameW(NULL, exePath, MAX_PATH);
    if (len == 0 || len + 5 >= MAX_PATH) { return false; }
    swprintf_s(newPath, MAX_PATH, L"%s.new", exePath);
    swprintf_s(oldPath, MAX_PATH, L"%s.old", exePath);
    return true;
}

void updaterCleanupOldBinary(bool retryBriefly) {
    wchar_t exePath[MAX_PATH] = { 0 };
    wchar_t newPath[MAX_PATH] = { 0 };
    wchar_t oldPath[MAX_PATH] = { 0 };
    if (!buildSiblingExePaths(exePath, newPath, oldPath)) { return; }

    DeleteFileW(newPath);

    int attempts = retryBriefly ? 15 : 1;
    for (int i = 0; i < attempts; i++) {
        if (GetFileAttributesW(oldPath) == INVALID_FILE_ATTRIBUTES) { break; }
        if (DeleteFileW(oldPath)) { break; }
        if (i + 1 < attempts) { Sleep(100); }
    }
}

static HINTERNET openWinHttpSession(const wchar_t* userAgent) {
    HINTERNET hSession = WinHttpOpen(
        userAgent,
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    if (hSession == NULL) {
        hSession = WinHttpOpen(
            userAgent,
            WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
            WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS,
            0
        );
    }
    return hSession;
}

static bool fetchReleaseJsonWinHttp(char** outJson, size_t* outLen) {
    *outJson = NULL;
    *outLen = 0;

    wchar_t userAgent[64] = { 0 };
    swprintf_s(userAgent, 64, L"ClipThat/%hs", CLIPTHAT_VERSION_STR);

    HINTERNET hSession = openWinHttpSession(userAgent);
    if (hSession == NULL) { return false; }

    HINTERNET hConnect = NULL;
    HINTERNET hRequest = NULL;
    char* buffer = NULL;
    bool ok = false;

    WinHttpSetTimeouts(hSession, 2000, 2500, 3000, 3500);

    hConnect = WinHttpConnect(hSession, CLIPTHAT_GITHUB_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (hConnect == NULL) { goto cleanup; }

    hRequest = WinHttpOpenRequest(
        hConnect, L"GET", CLIPTHAT_GITHUB_RELEASES_PATH,
        NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE
    );
    if (hRequest == NULL) { goto cleanup; }

    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

    const wchar_t* headers = L"Accept: application/vnd.github+json\r\n";
    if (!WinHttpSendRequest(hRequest, headers, (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        goto cleanup;
    }
    if (!WinHttpReceiveResponse(hRequest, NULL)) {
        goto cleanup;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    if (!WinHttpQueryHeaders(
            hRequest,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &statusCode,
            &statusSize,
            WINHTTP_NO_HEADER_INDEX) || statusCode != 200) {
        goto cleanup;
    }

    size_t cap = 16384;
    size_t total = 0;
    buffer = malloc(cap);
    if (buffer == NULL) { goto cleanup; }

    for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(hRequest, &avail)) { goto cleanup; }
        if (avail == 0) { break; }
        if (total + avail + 1 > UPDATER_MAX_JSON_BYTES) { goto cleanup; }

        if (total + avail + 1 > cap) {
            size_t newCap = cap * 2;
            while (newCap < total + avail + 1) { newCap *= 2; }
            if (newCap > UPDATER_MAX_JSON_BYTES) { newCap = UPDATER_MAX_JSON_BYTES; }
            char* grown = realloc(buffer, newCap);
            if (grown == NULL) { goto cleanup; }
            buffer = grown;
            cap = newCap;
        }

        DWORD readNow = 0;
        if (!WinHttpReadData(hRequest, buffer + total, avail, &readNow)) { goto cleanup; }
        if (readNow == 0) { break; }
        total += readNow;
    }

    buffer[total] = '\0';
    *outJson = buffer;
    *outLen = total;
    buffer = NULL;
    ok = (total > 0);

cleanup:
    free(buffer);
    if (hRequest != NULL) { WinHttpCloseHandle(hRequest); }
    if (hConnect != NULL) { WinHttpCloseHandle(hConnect); }
    WinHttpCloseHandle(hSession);
    return ok;
}

static bool downloadUrlToHandle(const char* urlUtf8, HANDLE hFile, size_t expectedSize) {
    wchar_t wideUrl[1024] = { 0 };
    if (MultiByteToWideChar(CP_UTF8, 0, urlUtf8, -1, wideUrl, 1024) == 0) {
        return false;
    }

    wchar_t host[256] = { 0 };
    wchar_t urlPath[1024] = { 0 };
    URL_COMPONENTSW uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = (DWORD)(sizeof(host) / sizeof(host[0]));
    uc.lpszUrlPath = urlPath;
    uc.dwUrlPathLength = (DWORD)(sizeof(urlPath) / sizeof(urlPath[0]));
    uc.lpszExtraInfo = NULL;
    uc.dwExtraInfoLength = 0;

    if (!WinHttpCrackUrl(wideUrl, 0, 0, &uc)) { return false; }
    if (uc.nScheme != INTERNET_SCHEME_HTTPS || host[0] == L'\0') { return false; }

    wchar_t userAgent[64] = { 0 };
    swprintf_s(userAgent, 64, L"ClipThat/%hs", CLIPTHAT_VERSION_STR);

    HINTERNET hSession = openWinHttpSession(userAgent);
    if (hSession == NULL) { return false; }

    HINTERNET hConnect = NULL;
    HINTERNET hRequest = NULL;
    char* chunk = NULL;
    bool ok = false;

    WinHttpSetTimeouts(hSession, 5000, 8000, 10000, 20000);

    hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
    if (hConnect == NULL) { goto cleanup; }

    hRequest = WinHttpOpenRequest(
        hConnect, L"GET", urlPath[0] != L'\0' ? urlPath : L"/",
        NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE
    );
    if (hRequest == NULL) { goto cleanup; }

    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        goto cleanup;
    }
    if (!WinHttpReceiveResponse(hRequest, NULL)) {
        goto cleanup;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    if (!WinHttpQueryHeaders(
            hRequest,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &statusCode,
            &statusSize,
            WINHTTP_NO_HEADER_INDEX) || statusCode != 200) {
        goto cleanup;
    }

    chunk = malloc(UPDATER_CHUNK_BYTES);
    if (chunk == NULL) { goto cleanup; }

    size_t totalDownloaded = 0;
    for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(hRequest, &avail)) { goto cleanup; }
        if (avail == 0) { break; }

        DWORD remaining = avail;
        while (remaining > 0) {
            DWORD toRead = (remaining > UPDATER_CHUNK_BYTES) ? (DWORD)UPDATER_CHUNK_BYTES : remaining;
            DWORD readNow = 0;
            if (!WinHttpReadData(hRequest, chunk, toRead, &readNow)) { goto cleanup; }
            if (readNow == 0) { break; }
            if (totalDownloaded + readNow > UPDATER_MAX_BINARY_BYTES) { goto cleanup; }

            DWORD written = 0;
            if (!WriteFile(hFile, chunk, readNow, &written, NULL) || written != readNow) {
                goto cleanup;
            }
            totalDownloaded += readNow;
            remaining -= readNow;
        }
    }

    if (totalDownloaded < UPDATER_MIN_PE_BYTES) { goto cleanup; }
    if (expectedSize > 0 && totalDownloaded != expectedSize) { goto cleanup; }
    FlushFileBuffers(hFile);
    ok = true;

cleanup:
    free(chunk);
    if (hRequest != NULL) { WinHttpCloseHandle(hRequest); }
    if (hConnect != NULL) { WinHttpCloseHandle(hConnect); }
    WinHttpCloseHandle(hSession);
    return ok;
}

bool updaterCheckAndApply(void (*releaseSingleInstance)(void), bool (*reacquireSingleInstance)(void)) {
    wchar_t exePath[MAX_PATH] = { 0 };
    wchar_t newPath[MAX_PATH] = { 0 };
    wchar_t oldPath[MAX_PATH] = { 0 };
    if (!buildSiblingExePaths(exePath, newPath, oldPath)) { return false; }

    char* json = NULL;
    size_t jsonLen = 0;
    if (!fetchReleaseJsonWinHttp(&json, &jsonLen)) {
        return false;
    }

    UpdaterReleaseInfo release;
    bool parsed = updaterParseReleaseJson(json, jsonLen, &release);
    free(json);
    if (!parsed) {
        return false;
    }

    UpdaterVersion currentVer = {
        CLIPTHAT_VERSION_MAJOR,
        CLIPTHAT_VERSION_MINOR,
        CLIPTHAT_VERSION_PATCH
    };
    if (updaterCompareVersion(release.version, currentVer) <= 0) {
        return false;
    }

    /* Check directory writeability before downloading the installer binary */
    HANDLE hNew = CreateFileW(newPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hNew == INVALID_HANDLE_VALUE) {
        return false;
    }
    bool dlOk = downloadUrlToHandle(release.downloadUrl, hNew, release.assetSize);
    CloseHandle(hNew);
    if (!dlOk) {
        DeleteFileW(newPath);
        return false;
    }

    if (!updaterReplaceBinaryAtomic(exePath, newPath, oldPath, UPDATER_MIN_PE_BYTES)) {
        DeleteFileW(newPath);
        return false;
    }

    if (releaseSingleInstance != NULL) {
        releaseSingleInstance();
    }

    wchar_t cmdLine[MAX_PATH + 64] = { 0 };
    swprintf_s(cmdLine, MAX_PATH + 64, L"\"%s\" --updated %hs", exePath, release.versionStr);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);

    if (!CreateProcessW(exePath, cmdLine, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        /* Roll back to original binary so the user is never left broken */
        MoveFileExW(oldPath, exePath, MOVEFILE_REPLACE_EXISTING);
        DeleteFileW(newPath);
        if (reacquireSingleInstance != NULL) {
            reacquireSingleInstance();
        }
        return false;
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}
