/* src/db.h */
#ifndef DB_H
#define DB_H

#include <sqlite3.h>

int db_open_and_init(const char *db_path, sqlite3 **out_db);

/* inserta o actualiza el asset.
 * Retorna: 
 *	1 si se inserto el registro
 *	2 si se actualizo un registro existente
 *	0 si ya existia con el mismo meta_payload (sin cambios)
 *     -1 en caso de erro */

int db_upsert_asset(
	sqlite3 *db,
	const char *asset_uri,
	const char *title,
	const char *entity,
	const char *provider,
	const char *meta_payload );

void db_close(sqlite3 *db);

#endif

