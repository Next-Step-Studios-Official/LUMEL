/* Lumel 2.0 SQLite module runtime, included only when sqlite is imported.
 *
 * Builtins:
 *   sqlite_exec(path, sql[, params])  -> { changes, last_id }
 *   sqlite_query(path, sql[, params]) -> list of row records
 *
 * The compiler builds programs that import sqlite with LM2_WITH_SQLITE and
 * compiles vendor/sqlite/sqlite3.c as a separate translation unit. When a
 * program does not import sqlite, this header defines a small no-op entry
 * point so the normal runtime stays self-contained.
 */
#ifndef LM2_SQLITE_H
#define LM2_SQLITE_H

#ifdef LM2_WITH_SQLITE
#include <limits.h>
#include "sqlite3.h"

static void lm2_sqlite_die(sqlite3* db, sqlite3_stmt* st, const char* msg) {
    if (st) sqlite3_finalize(st);
    if (db) sqlite3_close(db);
    lm_die(msg);
}

static void lm2_sqlite_db_die(sqlite3* db, sqlite3_stmt* st, const char* what) {
    char buf[1400];
    snprintf(buf, sizeof(buf), "sqlite: %s: %s", what, db ? sqlite3_errmsg(db) : "unknown error");
    lm2_sqlite_die(db, st, buf);
}

static sqlite3* lm2_sqlite_open(const char* path) {
    sqlite3* db = NULL;
    int rc;
    if (!path || !path[0]) lm_die("sqlite: database path is empty.");
    rc = sqlite3_open_v2(path, &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL);
    if (rc != SQLITE_OK) {
        char buf[1024];
        if (db) {
            snprintf(buf, sizeof(buf), "sqlite: could not open the database: %s", sqlite3_errmsg(db));
            sqlite3_close(db);
        } else {
            snprintf(buf, sizeof(buf), "sqlite: could not open the database: %s", sqlite3_errstr(rc));
        }
        lm_die(buf);
    }
    sqlite3_busy_timeout(db, 5000);
    rc = sqlite3_exec(db, "PRAGMA foreign_keys = ON;", NULL, NULL, NULL);
    if (rc != SQLITE_OK) lm2_sqlite_db_die(db, NULL, "could not enable foreign keys");
    return db;
}

static const char* lm2_sqlite_skip_tail(const char* p) {
    for (;;) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p == ';') { p++; continue; }
        if (p[0] == '-' && p[1] == '-') {
            p += 2;
            while (*p && *p != '\n') p++;
            continue;
        }
        if (p[0] == '/' && p[1] == '*') {
            p += 2;
            while (*p && !(p[0] == '*' && p[1] == '/')) p++;
            if (*p) p += 2;
            continue;
        }
        return p;
    }
}

static sqlite3_stmt* lm2_sqlite_prepare(sqlite3* db, const char* sql) {
    sqlite3_stmt* st = NULL;
    const char* tail = NULL;
    const char* rest;
    int rc;
    if (!sql) lm2_sqlite_die(db, NULL, "sqlite: SQL text is empty.");
    if (strlen(sql) > 2147483647UL) lm2_sqlite_die(db, NULL, "sqlite: SQL text is too long.");
    rc = sqlite3_prepare_v2(db, sql, -1, &st, &tail);
    if (rc != SQLITE_OK) lm2_sqlite_db_die(db, NULL, "SQL error");
    rest = lm2_sqlite_skip_tail(tail ? tail : "");
    if (*rest) lm2_sqlite_die(db, st, "sqlite: run one SQL statement at a time.");
    return st;
}

/* Bind values into a prepared statement. Returns the number of SQL parameters. */
static int lm2_sqlite_bind(sqlite3* db, sqlite3_stmt* st, LmValue paramsv, int has_params) {
    int want = sqlite3_bind_parameter_count(st);
    int n = 0;
    int i;
    if (has_params) {
        if (paramsv.kind != 5) lm2_sqlite_die(db, st, "sqlite: params must be a list.");
        n = paramsv.list->len;
    }
    if (n != want) {
        char msg[160];
        snprintf(msg, sizeof(msg), "sqlite: SQL expects %d values but got %d.", want, n);
        lm2_sqlite_die(db, st, msg);
    }
    for (i = 0; i < n; i++) {
        LmValue p = paramsv.list->items[i];
        int rc;
        if (p.kind == 3) {
            rc = sqlite3_bind_null(st, i + 1);
        } else if (p.kind == 2) {
            rc = sqlite3_bind_int(st, i + 1, p.b ? 1 : 0);
        } else if (p.kind == 1) {
            double d = p.num;
            if (d >= -9007199254740992.0 && d <= 9007199254740992.0 && d == (double)(sqlite3_int64)d) {
                rc = sqlite3_bind_int64(st, i + 1, (sqlite3_int64)d);
            } else {
                rc = sqlite3_bind_double(st, i + 1, d);
            }
        } else if (p.kind == 4) {
            if (strlen(p.s) > 2147483647UL) lm2_sqlite_die(db, st, "sqlite: text value is too large.");
            rc = sqlite3_bind_text(st, i + 1, p.s, -1, SQLITE_TRANSIENT);
        } else if (p.kind == LM2_BYTES) {
            Lm2Bytes* b = (Lm2Bytes*)LM2P(p);
            if (b->len > 2147483647UL) lm2_sqlite_die(db, st, "sqlite: bytes value is too large.");
            rc = sqlite3_bind_blob(st, i + 1, b->len ? (const void*)b->data : (const void*)"", (int)b->len, SQLITE_TRANSIENT);
        } else {
            lm2_sqlite_die(db, st, "sqlite: params can hold text, number, boolean, bytes or nothing.");
            return 0;
        }
        if (rc != SQLITE_OK) lm2_sqlite_db_die(db, st, "could not bind a value");
    }
    return want;
}

static LmValue lm2_sqlite_result_record(sqlite3_int64 changes, sqlite3_int64 last_id) {
    const char* keys[2] = { "changes", "last_id" };
    LmValue vals[2];
    vals[0] = lm_num((double)changes);
    vals[1] = lm_num((double)last_id);
    return lm2_record_from(2, keys, vals);
}

static LmValue lm2_sqlite_exec_value(LmValue pathv, LmValue sqlv, LmValue paramsv, int has_params) {
    sqlite3* db;
    sqlite3_stmt* st;
    sqlite3_int64 changes;
    sqlite3_int64 last_id;
    int rc;
    if (pathv.kind != 4) lm_die("sqlite_exec needs a database path text.");
    if (sqlv.kind != 4) lm_die("sqlite_exec needs SQL text.");
    db = lm2_sqlite_open(pathv.s);
    st = lm2_sqlite_prepare(db, sqlv.s);
    if (!st) {
        sqlite3_close(db);
        return lm2_sqlite_result_record(0, 0);
    }
    lm2_sqlite_bind(db, st, paramsv, has_params);
    do {
        rc = sqlite3_step(st);
    } while (rc == SQLITE_ROW);
    if (rc != SQLITE_DONE) lm2_sqlite_db_die(db, st, "SQL step failed");
    changes = sqlite3_changes(db);
    last_id = sqlite3_last_insert_rowid(db);
    sqlite3_finalize(st);
    sqlite3_close(db);
    return lm2_sqlite_result_record(changes, last_id);
}

static LmValue lm2_sqlite_query_value(LmValue pathv, LmValue sqlv, LmValue paramsv, int has_params) {
    sqlite3* db;
    sqlite3_stmt* st;
    LmValue rows;
    int rc;
    if (pathv.kind != 4) lm_die("sqlite_query needs a database path text.");
    if (sqlv.kind != 4) lm_die("sqlite_query needs SQL text.");
    db = lm2_sqlite_open(pathv.s);
    st = lm2_sqlite_prepare(db, sqlv.s);
    rows = lm_list_new();
    if (!st) {
        sqlite3_close(db);
        return rows;
    }
    lm2_sqlite_bind(db, st, paramsv, has_params);
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        int ncols = sqlite3_column_count(st);
        LmValue row = lm2_record_from(0, NULL, NULL);
        int i;
        for (i = 0; i < ncols; i++) {
            const char* cname = sqlite3_column_name(st, i);
            int t = sqlite3_column_type(st, i);
            LmValue val = lm_null();
            if (t == SQLITE_INTEGER) {
                val = lm_num((double)sqlite3_column_int64(st, i));
            } else if (t == SQLITE_FLOAT) {
                val = lm_num(sqlite3_column_double(st, i));
            } else if (t == SQLITE_TEXT) {
                const unsigned char* tx = sqlite3_column_text(st, i);
                val = lm_text(tx ? (const char*)tx : "");
            } else if (t == SQLITE_BLOB) {
                const void* blob = sqlite3_column_blob(st, i);
                int nb = sqlite3_column_bytes(st, i);
                val = lm2_bytes_new(nb > 0 ? blob : NULL, nb > 0 ? (size_t)nb : 0);
            }
            row = lm2_rec_put_cstr(row, cname ? cname : "column", val);
        }
        lm_append(rows, row);
    }
    if (rc != SQLITE_DONE) lm2_sqlite_db_die(db, st, "SQL query failed");
    sqlite3_finalize(st);
    sqlite3_close(db);
    return rows;
}

static LmValue lm2_sqlite_builtin(const char* name, int argc, LmValue* argv, int* handled) {
    if (strcmp(name, "sqlite_exec") == 0) {
        if (handled) *handled = 1;
        if (argc < 2 || argc > 3) lm_die("sqlite_exec needs a path, SQL text, and optional params.");
        return lm2_sqlite_exec_value(argv[0], argv[1], argc == 3 ? argv[2] : lm_null(), argc == 3);
    }
    if (strcmp(name, "sqlite_query") == 0) {
        if (handled) *handled = 1;
        if (argc < 2 || argc > 3) lm_die("sqlite_query needs a path, SQL text, and optional params.");
        return lm2_sqlite_query_value(argv[0], argv[1], argc == 3 ? argv[2] : lm_null(), argc == 3);
    }
    if (handled) *handled = 0;
    return lm_null();
}
#else
static LmValue lm2_sqlite_builtin(const char* name, int argc, LmValue* argv, int* handled) {
    (void)name;
    (void)argc;
    (void)argv;
    if (handled) *handled = 0;
    return lm_null();
}
#endif

#endif
