/* src/main.c */
#include "auth.h"
#include "db.h"
#include "spotify.h"

#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>

static void print_usage(const char *prog) {
    fprintf(stderr, "Uso: %s <spotify_track_id> [ruta_db.sqlite]\n", prog);
    fprintf(stderr, "Ejemplo: %s 4PTG3Z6ehGkBFm3T0YwG36 ./second_brain.db\n", prog);
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    const char *track_id = argv[1];
    const char *db_path = (argc == 3) ? argv[2] : "./spotify_assets.db";

    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        fprintf(stderr, "Error: curl_global_init falló\n");
        return EXIT_FAILURE;
    }

    int exit_code = EXIT_FAILURE;
    char *token = NULL;
    sqlite3 *db = NULL;
    SpotifyTrack track = {0};

    token = spotify_get_access_token();
    if (!token) {
        goto cleanup;
    }

    if (spotify_fetch_track(token, track_id, &track) != 0) {
        goto cleanup;
    }

    if (db_open_and_init(db_path, &db) != 0) {
        goto cleanup;
    }

    char asset_uri[128];
    snprintf(asset_uri, sizeof(asset_uri), "spotify:track:%s", track_id);

    int status = db_upsert_asset(db, asset_uri, track.title, "track", "spotify", track.raw_json);
    if (status < 0) {
        goto cleanup;
    } else if (status == 1) {
        printf("[INSERTADO] %s -> \"%s\"\n", asset_uri, track.title);
    } else if (status == 2) {
        printf("[ACTUALIZADO + HISTORIAL] %s -> \"%s\"\n", asset_uri, track.title);
    } else {
        printf("[SIN CAMBIOS] %s -> \"%s\"\n", asset_uri, track.title);
    }

    exit_code = EXIT_SUCCESS;

cleanup:
    spotify_track_free(&track);
    free(token);
    if (db) sqlite3_close(db);
    curl_global_cleanup();
    return exit_code;
}
