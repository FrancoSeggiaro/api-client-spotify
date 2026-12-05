/* src/spotify.c */
#include "spotify.h"

#include <cjson/cJSON.h>
#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *data;
    size_t size;
} Buffer;

static size_t write_cb(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t realsize = size * nmemb;
    Buffer *mem = (Buffer *)userp;

    char *ptr = realloc(mem->data, mem->size + realsize + 1);
    if (!ptr) {
        fprintf(stderr, "Error: sin memoria en write_cb\n");
        return 0;
    }

    mem->data = ptr;
    memcpy(&(mem->data[mem->size]), contents, realsize);
    mem->size += realsize;
    mem->data[mem->size] = '\0';
    return realsize;
}

static char *dup_str(const char *s) {
    if (!s) return NULL;
    size_t len = strlen(s) + 1;
    char *copy = malloc(len);
    if (copy) {
        memcpy(copy, s, len);
    }
    return copy;
}

int spotify_fetch_track(const char *access_token, const char *track_id, SpotifyTrack *out) {
    if (!access_token || !track_id || !out || track_id[0] == '\0') {
        return -1;
    }

    out->title = NULL;
    out->raw_json = NULL;

    CURL *curl = curl_easy_init();
    if (!curl) {
        fprintf(stderr, "Error: no se pudo inicializar libcurl para track\n");
        return -1;
    }

    char *escaped_id = curl_easy_escape(curl, track_id, 0);
    if (!escaped_id) {
        curl_easy_cleanup(curl);
        return -1;
    }

    char url[256];
    snprintf(url, sizeof(url), "https://api.spotify.com/v1/tracks/%s", escaped_id);
    curl_free(escaped_id);

    size_t auth_len = strlen("Authorization: Bearer ") + strlen(access_token) + 1;
    char *auth_header = malloc(auth_len);
    if (!auth_header) {
        curl_easy_cleanup(curl);
        return -1;
    }
    snprintf(auth_header, auth_len, "Authorization: Bearer %s", access_token);

    struct curl_slist *headers = NULL;
    headers = curl_slist_append(headers, auth_header);
    headers = curl_slist_append(headers, "Accept: application/json");

    Buffer resp = { .data = calloc(1, 1), .size = 0 };
    if (!resp.data) {
        free(auth_header);
        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);
        return -1;
    }

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);

    CURLcode res = curl_easy_perform(curl);
    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

    free(auth_header);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        fprintf(stderr, "Error en petición GET track: %s\n", curl_easy_strerror(res));
        free(resp.data);
        return -1;
    }

    if (http_code != 200) {
        fprintf(stderr, "Error HTTP %ld al consultar track '%s': %s\n",
                http_code, track_id, resp.data);
        free(resp.data);
        return -1;
    }

    cJSON *json = cJSON_Parse(resp.data);
    if (!json) {
        fprintf(stderr, "Error al parsear JSON del track\n");
        free(resp.data);
        return -1;
    }

    const cJSON *name_item = cJSON_GetObjectItemCaseSensitive(json, "name");
    if (!cJSON_IsString(name_item) || name_item->valuestring == NULL) {
        fprintf(stderr, "Error: campo 'name' faltante en respuesta de track\n");
        cJSON_Delete(json);
        free(resp.data);
        return -1;
    }

    out->title = dup_str(name_item->valuestring);
    out->raw_json = resp.data;
    cJSON_Delete(json);

    if (!out->title) {
        spotify_track_free(out);
        return -1;
    }

    return 0;
}

void spotify_track_free(SpotifyTrack *track) {
    if (!track) return;
    free(track->title);
    free(track->raw_json);
    track->title = NULL;
    track->raw_json = NULL;
}
