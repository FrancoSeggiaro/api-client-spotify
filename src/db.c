/* src/db.c */
#include "db.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *SCHEMA_SQL =
    "CREATE TABLE IF NOT EXISTS assets ("
    "    id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "    asset_uri TEXT UNIQUE NOT NULL,"
    "    title TEXT,"
    "    entity TEXT NOT NULL,"
    "    provider TEXT NOT NULL,"
    "    created_at DATETIME DEFAULT CURRENT_TIMESTAMP,"
    "    updated_at DATETIME DEFAULT CURRENT_TIMESTAMP,"
    "    meta_payload TEXT"
    ");"
    "CREATE TABLE IF NOT EXISTS assets_history ("
    "    id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "    asset_id INTEGER NOT NULL,"
    "    changed_at DATETIME DEFAULT CURRENT_TIMESTAMP,"
    "    history_payload TEXT NOT NULL,"
    "    FOREIGN KEY (asset_id) REFERENCES assets (id) ON DELETE CASCADE"
    ");";

int db_open_and_init(const char *db_path, sqlite3 **out_db) {
    if (!db_path || !out_db) return -1;

    sqlite3 *db = NULL;
    if (sqlite3_open(db_path, &db) != SQLITE_OK) {
        fprintf(stderr, "Error al abrir SQLite '%s': %s\n",
                db_path, db ? sqlite3_errmsg(db) : "sin memoria");
        if (db) sqlite3_close(db);
        return -1;
    }

    char *err_msg = NULL;
    if (sqlite3_exec(db, "PRAGMA foreign_keys = ON", NULL, NULL, &err_msg) != SQLITE_OK) {
        fprintf(stderr, "Error al activar foreign_keys SQLite: %s\n",
                err_msg ? err_msg : "error desconocido");
        sqlite3_free(err_msg);
        sqlite3_close(db);
        return -1;
    }
	
    if (sqlite3_exec(db, SCHEMA_SQL, NULL, NULL, &err_msg) != SQLITE_OK) {
        fprintf(stderr, "Error al inicializar esquema SQLite: %s\n",
                err_msg ? err_msg : "error desconocido");
        sqlite3_free(err_msg);
        sqlite3_close(db);
        return -1;
    }
	
    *out_db = db;
    return 0;
}

void db_close(sqlite3 *db){
	if(db){
		sqlite3_close(db);
	}
}


int db_upsert_asset(
    sqlite3 *db,
    const char *asset_uri,
    const char *title,
    const char *entity,
    const char *provider,
    const char *meta_payload
) {
    if (!db || !asset_uri || !entity || !provider || !meta_payload) {
        return -1;
    }

    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error al iniciar transacción: %s\n", sqlite3_errmsg(db));
        return -1;
    }

    sqlite3_stmt *sel = NULL;
    const char *sel_sql = "SELECT id, meta_payload FROM assets WHERE asset_uri = ?1;";
    if (sqlite3_prepare_v2(db, sel_sql, -1, &sel, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error preparando SELECT: %s\n", sqlite3_errmsg(db));
        sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
        return -1;
    }

    sqlite3_bind_text(sel, 1, asset_uri, -1, SQLITE_STATIC);

    int rc = sqlite3_step(sel);
    if (rc == SQLITE_ROW) {
        sqlite3_int64 asset_id = sqlite3_column_int64(sel, 0);
        const unsigned char *old_payload_u = sqlite3_column_text(sel, 1);
        const char *old_payload = old_payload_u ? (const char *)old_payload_u : "";

        if (strcmp(old_payload, meta_payload) == 0) {
            sqlite3_finalize(sel);
            sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL);
            return 0;
        }

        /* 1. Guardar snapshot anterior en assets_history */
        sqlite3_stmt *ins_hist = NULL;
        const char *hist_sql =
            "INSERT INTO assets_history (asset_id, history_payload) VALUES (?1, ?2);";
        if (sqlite3_prepare_v2(db, hist_sql, -1, &ins_hist, NULL) != SQLITE_OK) {
            fprintf(stderr, "Error preparando INSERT historial: %s\n", sqlite3_errmsg(db));
            sqlite3_finalize(sel);
            sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
            return -1;
        }
        sqlite3_bind_int64(ins_hist, 1, asset_id);
        sqlite3_bind_text(ins_hist, 2, old_payload, -1, SQLITE_TRANSIENT);

        if (sqlite3_step(ins_hist) != SQLITE_DONE) {
            fprintf(stderr, "Error insertando en assets_history: %s\n", sqlite3_errmsg(db));
            sqlite3_finalize(ins_hist);
            sqlite3_finalize(sel);
            sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
            return -1;
        }
        sqlite3_finalize(ins_hist);

        /* 2. Actualizar fila actual en assets */
        sqlite3_stmt *upd = NULL;
        const char *upd_sql =
            "UPDATE assets "
            "SET title = ?1, entity = ?2, provider = ?3, meta_payload = ?4, updated_at = CURRENT_TIMESTAMP "
            "WHERE id = ?5;";
        if (sqlite3_prepare_v2(db, upd_sql, -1, &upd, NULL) != SQLITE_OK) {
            fprintf(stderr, "Error preparando UPDATE assets: %s\n", sqlite3_errmsg(db));
            sqlite3_finalize(sel);
            sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
            return -1;
        }
        sqlite3_bind_text(upd, 1, title, -1, SQLITE_STATIC);
        sqlite3_bind_text(upd, 2, entity, -1, SQLITE_STATIC);
        sqlite3_bind_text(upd, 3, provider, -1, SQLITE_STATIC);
        sqlite3_bind_text(upd, 4, meta_payload, -1, SQLITE_STATIC);
        sqlite3_bind_int64(upd, 5, asset_id);

        if (sqlite3_step(upd) != SQLITE_DONE) {
            fprintf(stderr, "Error actualizando assets: %s\n", sqlite3_errmsg(db));
            sqlite3_finalize(upd);
            sqlite3_finalize(sel);
            sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
            return -1;
        }
        sqlite3_finalize(upd);
        sqlite3_finalize(sel);

        if (sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
            fprintf(stderr, "Error en COMMIT: %s\n", sqlite3_errmsg(db));
            return -1;
        }
        return 2;
    }

    sqlite3_finalize(sel);

    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error consultando assets: %s\n", sqlite3_errmsg(db));
        sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
        return -1;
    }

    /* Registro nuevo */
    sqlite3_stmt *ins = NULL;
    const char *ins_sql =
        "INSERT INTO assets (asset_uri, title, entity, provider, meta_payload) "
        "VALUES (?1, ?2, ?3, ?4, ?5);";
    if (sqlite3_prepare_v2(db, ins_sql, -1, &ins, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error preparando INSERT assets: %s\n", sqlite3_errmsg(db));
        sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
        return -1;
    }

    sqlite3_bind_text(ins, 1, asset_uri, -1, SQLITE_STATIC);
    sqlite3_bind_text(ins, 2, title, -1, SQLITE_STATIC);
    sqlite3_bind_text(ins, 3, entity, -1, SQLITE_STATIC);
    sqlite3_bind_text(ins, 4, provider, -1, SQLITE_STATIC);
    sqlite3_bind_text(ins, 5, meta_payload, -1, SQLITE_STATIC);

    if (sqlite3_step(ins) != SQLITE_DONE) {
        fprintf(stderr, "Error insertando en assets: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(ins);
        sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
        return -1;
    }

    sqlite3_finalize(ins);

    if (sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error en COMMIT: %s\n", sqlite3_errmsg(db));
        return -1;
    }

    return 1;
}

