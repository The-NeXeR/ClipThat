#ifndef CLIPTHAT_UPDATER_H
#define CLIPTHAT_UPDATER_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

typedef struct UpdaterVersion {
    int major;
    int minor;
    int patch;
} UpdaterVersion;

typedef struct UpdaterReleaseInfo {
    UpdaterVersion version;
    char versionStr[32];
    char downloadUrl[512];
    char assetName[128];
    size_t assetSize;
} UpdaterReleaseInfo;

bool updaterParseVersion(const char* text, UpdaterVersion* outVer);
int updaterCompareVersion(UpdaterVersion a, UpdaterVersion b);
bool updaterIsTrustedUrl(const char* url);
bool updaterParseReleaseJson(const char* json, size_t jsonLen, UpdaterReleaseInfo* outInfo);
bool updaterValidatePeFile(const wchar_t* filePath, size_t minBytes);
bool updaterReplaceBinaryAtomic(const wchar_t* currentExePath, const wchar_t* newExePath, const wchar_t* oldExePath, size_t minPeBytes);
bool updaterParseUpdatedArg(const char* cmdLine, wchar_t* outVersion, size_t outChars);
void updaterCleanupOldBinary(bool retryBriefly);
bool updaterCheckAndApply(void (*releaseSingleInstance)(void), bool (*reacquireSingleInstance)(void));

#endif // !CLIPTHAT_UPDATER_H
