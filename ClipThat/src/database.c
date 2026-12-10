#include "database.h"
#include "sqlite3.h"
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <windows.h>
#include "history.h"



Database* databaseCreate(const wchar_t* path) {
	if (!path) return NULL;

	Database* db = calloc(1, sizeof(Database));
	if (!db) return NULL;

	size_t pLen = wcslen(path) + 1;
	db->path = malloc(pLen * sizeof(wchar_t));
	if (!db->path) {
		free(db);
		return NULL;
	}
	wcscpy_s(db->path, pLen, path);

	if (!databaseOpen(db)) {
		databaseDestroy(db);
		return NULL;
	}
	if (!databaseInit(db)) {
		databaseDestroy(db);
		return NULL;
	}
	return db;
}

void databaseDestroy(Database* db) {
	if (!db) return;
	databaseClose(db);
	free(db->path);
	db->path = NULL;
	free(db);
}
bool databaseOpen(Database* db) {
	if (!db || !db->path) return false;
	if (db->handle != NULL) return true; // already open
	// SQLITE_OPEN16, Windows uses UTF-16, so we can use the path directly
	int rc = sqlite3_open16(db->path, &db->handle);
	if (rc != SQLITE_OK) {
		if (db->handle != NULL)
		{
			OutputDebugStringA(sqlite3_errmsg(db->handle));
			sqlite3_close(db->handle);
			db->handle = NULL;
		}
		return false;
	}

	// WAL mode is enabled for better performance
	rc = sqlite3_exec(db->handle, "PRAGMA journal_mode=WAL;", NULL, NULL, NULL);

	if (rc != SQLITE_OK) {
		OutputDebugStringA("SQLite WAL mode failed.\n");
		databaseClose(db);
		return false;
	}
	rc = sqlite3_exec(db->handle, "PRAGMA foreign_keys=ON;", NULL, NULL, NULL);

	if (rc != SQLITE_OK) {
		OutputDebugStringA("SQLite Foreign key failed.\n");
		databaseClose(db);
		return false;
	}

	rc = sqlite3_exec(db->handle, "PRAGMA busy_timeout = 5000;", NULL, NULL, NULL);

	if (rc != SQLITE_OK) {
		OutputDebugStringA("SQLite busy timeout failed.\n");
		databaseClose(db);
		return false;
	}

	rc = sqlite3_exec(db->handle, "PRAGMA synchronous = NORMAL;", NULL, NULL, NULL);

	if (rc != SQLITE_OK) {
		OutputDebugStringA("SQLite synchronous mode failed.\n");
		databaseClose(db);
		return false;
	}


	return true;
}

void databaseClose(Database* db) {
	if (!db || !db->handle) return;
	int retCode = sqlite3_close_v2(db->handle);
	if (retCode != SQLITE_OK) {
		OutputDebugStringA("SQLite close failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		return;
	}
	db->handle = NULL;
}


/*

	Schema for the database:
	Fuck SQLite, and its Documentation.

*/

// Schema v3 adds `pinned` and a composite index on (pinned DESC, lastUsed DESC, id DESC)
// so loads, searches, and pruning keep pinned entries first without full-table sorts.
static const char* schemaV3 =
	"BEGIN TRANSACTION;"
	"CREATE TABLE IF NOT EXISTS cHistory ("
	"id INTEGER PRIMARY KEY AUTOINCREMENT,"
	"text TEXT NOT NULL UNIQUE,"
	"cDate INTEGER NOT NULL DEFAULT (strftime('%s','now')),"
	"lastUsed INTEGER NOT NULL DEFAULT (strftime('%s','now')),"
	"pinned INTEGER NOT NULL DEFAULT 0"
	");"
	"CREATE INDEX IF NOT EXISTS idx_cHistory_pinned_lastUsed "
	"ON cHistory (pinned DESC, lastUsed DESC, id DESC);"
	"PRAGMA user_version = 3;"
	"COMMIT;";

static bool databaseSetVersion(Database* db, int version) {
	char sql[64];
	sprintf_s(sql, sizeof(sql), "PRAGMA user_version = %d;", version);
	int rc = sqlite3_exec(db->handle, sql, NULL, NULL, NULL);
	if (rc != SQLITE_OK) {
		OutputDebugStringA("SQLite version stamp failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		return false;
	}
	return true;
}

static bool databaseGetVersion(Database* db, int* version) {
	sqlite3_stmt* stmt = NULL;
	if (sqlite3_prepare_v2(db->handle, "PRAGMA user_version;", -1, &stmt, NULL) != SQLITE_OK) {
		return false;
	}
	if (sqlite3_step(stmt) == SQLITE_ROW) {
		*version = sqlite3_column_int(stmt, 0);
	}
	sqlite3_finalize(stmt);
	return true;
}

static bool databaseTableExists(Database* db, bool* exists) {
	sqlite3_stmt* stmt = NULL;
	if (sqlite3_prepare_v2(db->handle, "SELECT 1 FROM sqlite_master WHERE type='table' AND name='cHistory';", -1, &stmt, NULL) != SQLITE_OK) {
		return false;
	}
	*exists = (sqlite3_step(stmt) == SQLITE_ROW);
	sqlite3_finalize(stmt);
	return true;
}

static bool databaseMigrateV1(Database* db) {
	const char* migration =
		"BEGIN TRANSACTION;"
		"CREATE TABLE cHistory_v2 ("
		"id INTEGER PRIMARY KEY AUTOINCREMENT,"
		"text TEXT NOT NULL UNIQUE,"
		"cDate INTEGER NOT NULL DEFAULT (strftime('%s','now')),"
		"lastUsed INTEGER NOT NULL DEFAULT (strftime('%s','now'))"
		");"
		"INSERT INTO cHistory_v2 (text, cDate, lastUsed) "
		"SELECT text, cDate, id FROM cHistory ORDER BY id;"
		"DROP TABLE cHistory;"
		"ALTER TABLE cHistory_v2 RENAME TO cHistory;"
		"COMMIT;";
	char* errMessage = NULL;
	int rc = sqlite3_exec(db->handle, migration, NULL, NULL, &errMessage);
	if (rc != SQLITE_OK) {
		OutputDebugStringA("Database migration failed: ");
		if (errMessage != NULL) {
			OutputDebugStringA(errMessage);
			OutputDebugStringA("\n");
			sqlite3_free(errMessage);
		}
		sqlite3_exec(db->handle, "ROLLBACK;", NULL, NULL, NULL);
		return false;
	}
	return databaseSetVersion(db, 2);
}

// Atomic v2 -> v3 upgrade: `ADD COLUMN ... DEFAULT 0` is O(1) metadata-only in SQLite,
// and stamping PRAGMA user_version = 3 inside the same transaction prevents partial upgrades.
static bool databaseMigrateV2ToV3(Database* db) {
	const char* migration =
		"BEGIN TRANSACTION;"
		"ALTER TABLE cHistory ADD COLUMN pinned INTEGER NOT NULL DEFAULT 0;"
		"CREATE INDEX IF NOT EXISTS idx_cHistory_pinned_lastUsed "
		"ON cHistory (pinned DESC, lastUsed DESC, id DESC);"
		"PRAGMA user_version = 3;"
		"COMMIT;";

	char* errMessage = NULL;
	int rc = sqlite3_exec(db->handle, migration, NULL, NULL, &errMessage);
	if (rc != SQLITE_OK) {
		OutputDebugStringA("Database migration v2->v3 failed: ");
		if (errMessage != NULL) {
			OutputDebugStringA(errMessage);
			OutputDebugStringA("\n");
			sqlite3_free(errMessage);
		}
		sqlite3_exec(db->handle, "ROLLBACK;", NULL, NULL, NULL);
		return false;
	}
	return true;
}

bool databaseInit(Database* db) {
	if (!db || !db->handle) return false;

	int version = 0;
	if (!databaseGetVersion(db, &version)) { return false; }

	// Downgrade guard: never risk corrupting a newer schema from a future version.
	if (version > 3) {
		OutputDebugStringA("Database version is newer than this ClipThat build supports.\n");
		return false;
	}

	bool tableExists = false;
	if (!databaseTableExists(db, &tableExists)) { return false; }

	if (!tableExists) {
		char* errMessage = NULL;
		int rc = sqlite3_exec(db->handle, schemaV3, NULL, NULL, &errMessage);
		if (rc != SQLITE_OK) {
			OutputDebugStringA("Database initialization failed: ");
			if (errMessage != NULL) {
				OutputDebugStringA(errMessage);
				OutputDebugStringA("\n");
				sqlite3_free(errMessage);
			}
			sqlite3_exec(db->handle, "ROLLBACK;", NULL, NULL, NULL);
			return false;
		}
		return true;
	}

	// Chained migrations: v1 -> v2 -> v3 upgrades cleanly in a single startup.
	if (version < 2) {
		if (!databaseMigrateV1(db)) { return false; }
		version = 2;
	}
	if (version < 3) {
		if (!databaseMigrateV2ToV3(db)) { return false; }
	}

	return true;
}

static bool appendHistoryEntry(ClipboardEntry** head, ClipboardEntry** tail, const wchar_t* content, long long firstCopied, long long lastUsed, bool pinned) {
	ClipboardEntry* entry = calloc(1, sizeof(*entry));
	if (entry == NULL) { return false; }
	size_t length = wcslen(content) + 1;
	entry->text = malloc(length * sizeof(wchar_t));
	if (entry->text == NULL) {
		free(entry);
		return false;
	}
	wcscpy_s(entry->text, length, content);
	entry->length = length - 1;
	entry->firstCopied = firstCopied;
	entry->lastUsed = lastUsed;
	entry->pinned = pinned;
	entry->next = NULL;
	if (*head == NULL) {
		*head = entry;
	}
	else {
		(*tail)->next = entry;
	}
	*tail = entry;
	return true;
}

bool databaseSearchH(Database* db, const wchar_t* query, int maxResults, ClipboardEntry** results) {
	if (db == NULL || db->handle == NULL || results == NULL) { return false; }
	*results = NULL;
	if (query == NULL || query[0] == L'\0' || maxResults < 1) { return true; }

	sqlite3_stmt* stmt = NULL;
	const char* sql = "SELECT text, cDate, lastUsed, pinned FROM cHistory ORDER BY pinned DESC, lastUsed DESC, id DESC;";

	int rc = sqlite3_prepare_v2(db->handle, sql, -1, &stmt, NULL);
	if (rc != SQLITE_OK) {
		OutputDebugStringA("SQLite search prepare failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		return false;
	}

	ClipboardEntry* tail = NULL;
	int matchCount = 0;
	while (matchCount < maxResults) {
		rc = sqlite3_step(stmt);
		if (rc == SQLITE_DONE) { break; }
		if (rc != SQLITE_ROW) {
			OutputDebugStringA("SQLite search step failed: ");
			OutputDebugStringA(sqlite3_errmsg(db->handle));
			break;
		}
		const wchar_t* content = (const wchar_t*)sqlite3_column_text16(stmt, 0);
		if (content == NULL || !historyMatchesQuery(content, query)) { continue; }
		if (!appendHistoryEntry(results, &tail, content, sqlite3_column_int64(stmt, 1), sqlite3_column_int64(stmt, 2), sqlite3_column_int(stmt, 3) != 0)) {
			break;
		}
		matchCount++;
	}

	sqlite3_finalize(stmt);

	if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
		historyClear(results);
		return false;
	}
	return true;
}

bool databaseTouchH(Database* db, const wchar_t* text, int maxDbCount) {
	if (!db || !db->handle || !text || text[0] == L'\0' || maxDbCount < 1) return false;

	const char* upsertSql =
		"INSERT INTO cHistory (text, cDate, lastUsed) "
		"VALUES (?1, strftime('%s','now'), strftime('%s','now')) "
		"ON CONFLICT(text) DO UPDATE SET lastUsed = strftime('%s','now');";

	sqlite3_stmt* stmt = NULL;
	int rc = sqlite3_prepare_v2(db->handle, upsertSql, -1, &stmt, NULL);
	if (rc != SQLITE_OK) {
		OutputDebugStringA("SQLite upsert prepare failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		return false;
	}
	rc = sqlite3_bind_text16(stmt, 1, text, -1, SQLITE_TRANSIENT);
	if (rc != SQLITE_OK) {
		OutputDebugStringA("SQLite upsert bind failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		sqlite3_finalize(stmt);
		return false;
	}
	rc = sqlite3_step(stmt);
	if (rc != SQLITE_DONE) {
		OutputDebugStringA("SQLite upsert step failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		sqlite3_finalize(stmt);
		return false;
	}
	sqlite3_finalize(stmt);

	// Filter `pinned = 0` on both outer DELETE and inner SELECT so pinned rows never get
	// evicted and don't consume the user's maxDbCount budget for regular history.
	const char* pruneSql =
		"DELETE FROM cHistory WHERE pinned = 0 AND id NOT IN "
		"(SELECT id FROM cHistory WHERE pinned = 0 ORDER BY lastUsed DESC, id DESC LIMIT ?1);";

	stmt = NULL;
	rc = sqlite3_prepare_v2(db->handle, pruneSql, -1, &stmt, NULL);
	if (rc != SQLITE_OK) {
		OutputDebugStringA("SQLite prune prepare failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		return false;
	}
	rc = sqlite3_bind_int(stmt, 1, maxDbCount);
	if (rc != SQLITE_OK) {
		OutputDebugStringA("SQLite prune bind failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		sqlite3_finalize(stmt);
		return false;
	}
	rc = sqlite3_step(stmt);
	if (rc != SQLITE_DONE) {
		OutputDebugStringA("SQLite prune step failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		sqlite3_finalize(stmt);
		return false;
	}
	sqlite3_finalize(stmt);

	return true;
}

bool databaseLoadH(Database* db, ClipboardEntry** head, int limit) {
	if (db == NULL || db->handle == NULL || head == NULL || limit < 1) { return false; }

	*head = NULL;
	ClipboardEntry* tail = NULL;

	sqlite3_stmt* stmt = NULL;
	// Load ALL pinned rows plus up to `limit` unpinned rows so a tight ramHistoryCount
	// doesn't hide pinned snippets or crowd out normal clipboard history.
	const char* sql =
		"SELECT text, cDate, lastUsed, pinned FROM ("
		"  SELECT id, text, cDate, lastUsed, pinned FROM cHistory WHERE pinned = 1 "
		"  UNION ALL "
		"  SELECT id, text, cDate, lastUsed, pinned FROM ("
		"    SELECT id, text, cDate, lastUsed, pinned "
		"    FROM cHistory WHERE pinned = 0 "
		"    ORDER BY lastUsed DESC, id DESC LIMIT ?1"
		"  )"
		") ORDER BY pinned DESC, lastUsed DESC, id DESC;";

	int rc = sqlite3_prepare_v2(db->handle, sql, -1, &stmt, NULL);
	if (rc != SQLITE_OK) { return false; }

	rc = sqlite3_bind_int(stmt, 1, limit);
	if (rc != SQLITE_OK) {
		sqlite3_finalize(stmt);
		return false;
	}

	bool done = true;
	while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
		const wchar_t* content = (const wchar_t*)sqlite3_column_text16(stmt, 0);
		if (content == NULL) {
			done = false;
			break;
		}
		if (!appendHistoryEntry(head, &tail, content, sqlite3_column_int64(stmt, 1), sqlite3_column_int64(stmt, 2), sqlite3_column_int(stmt, 3) != 0)) {
			done = false;
			break;
		}
	}

	sqlite3_finalize(stmt);

	if (!done || rc != SQLITE_DONE) {
		historyClear(head);
		return false;
	}

	return true;
}

bool databaseFlushH(Database* db) {
	if (!db || !db->handle) return false;
	int returnSQL = sqlite3_exec(db->handle, "BEGIN TRANSACTION;", NULL, NULL, NULL);
	if (returnSQL != SQLITE_OK) {
		OutputDebugStringA("SQLite transaction begin failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		return false;
	}
	// Keep pinned entries intact when flushing history.
	returnSQL = sqlite3_exec(db->handle, "DELETE FROM cHistory WHERE pinned = 0;", NULL, NULL, NULL);
	if (returnSQL != SQLITE_OK) {
		OutputDebugStringA("SQLite delete failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		sqlite3_exec(db->handle, "ROLLBACK;", NULL, NULL, NULL);
		return false;
	}
	returnSQL = sqlite3_exec(db->handle, "COMMIT;", NULL, NULL, NULL);
	if (returnSQL != SQLITE_OK) {
		OutputDebugStringA("SQLite commit failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		OutputDebugStringA("\n");
		sqlite3_exec(db->handle, "ROLLBACK;", NULL, NULL, NULL);
		return false;
	}
	return true;
}

bool databaseSetPinned(Database* db, const wchar_t* text, bool pinned) {
	if (!db || !db->handle || !text || text[0] == L'\0') { return false; }

	// UPSERT updates only `pinned` when the row already exists (preserving cDate/lastUsed),
	// while still persisting the item if an earlier touch missed it.
	const char* sql =
		"INSERT INTO cHistory (text, cDate, lastUsed, pinned) "
		"VALUES (?1, strftime('%s','now'), strftime('%s','now'), ?2) "
		"ON CONFLICT(text) DO UPDATE SET pinned = excluded.pinned;";

	sqlite3_stmt* stmt = NULL;
	int rc = sqlite3_prepare_v2(db->handle, sql, -1, &stmt, NULL);
	if (rc != SQLITE_OK) {
		OutputDebugStringA("SQLite setPinned prepare failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		return false;
	}
	rc = sqlite3_bind_text16(stmt, 1, text, -1, SQLITE_TRANSIENT);
	if (rc != SQLITE_OK) {
		sqlite3_finalize(stmt);
		return false;
	}
	rc = sqlite3_bind_int(stmt, 2, pinned ? 1 : 0);
	if (rc != SQLITE_OK) {
		sqlite3_finalize(stmt);
		return false;
	}
	rc = sqlite3_step(stmt);
	sqlite3_finalize(stmt);
	if (rc != SQLITE_DONE) {
		OutputDebugStringA("SQLite setPinned step failed: ");
		OutputDebugStringA(sqlite3_errmsg(db->handle));
		return false;
	}
	return true;
}

bool databaseDeleteEntry(Database* db, const wchar_t* text) {
	if (!db || !db->handle || !text || text[0] == L'\0') { return false; }
	const char* sql = "DELETE FROM cHistory WHERE text = ?1;";
	sqlite3_stmt* stmt = NULL;
	if (sqlite3_prepare_v2(db->handle, sql, -1, &stmt, NULL) != SQLITE_OK) {
		return false;
	}
	if (sqlite3_bind_text16(stmt, 1, text, -1, SQLITE_TRANSIENT) != SQLITE_OK) {
		sqlite3_finalize(stmt);
		return false;
	}
	int rc = sqlite3_step(stmt);
	sqlite3_finalize(stmt);
	return rc == SQLITE_DONE;
}

int databaseCountH(Database* db) {
	if (!db || !db->handle) { return -1; }
	const char* sql = "SELECT COUNT(*) FROM cHistory;";
	sqlite3_stmt* stmt = NULL;
	if (sqlite3_prepare_v2(db->handle, sql, -1, &stmt, NULL) != SQLITE_OK) {
		return -1;
	}
	int count = -1;
	if (sqlite3_step(stmt) == SQLITE_ROW) {
		count = sqlite3_column_int(stmt, 0);
	}
	sqlite3_finalize(stmt);
	return count;
}
