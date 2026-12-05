/* src/auth.c */
#include "auth.h"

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

char *spotify_get_access_token(void) {
    const char *client_id = getenv("SPOTIFY_CLIENT_ID");
    const char *client_secret = getenv("SPOTIFY_CLIENT_SECRET");

    if (!client_id || !client_secret || client_id[0] == '\0' || client_secret[0] == '\0') {
        fprintf(stderr, "Error: define SPOTIFY_CLIENT_ID y SPOTIFY_CLIENT_SECRET\n");
        return NULL;
    }

    CURL *curl = curl_easy_init();
    if (!curl) {
        fprintf(stderr, "Error: no se pudo inicializar libcurl para auth\n");
        return NULL;
    }

    Buffer resp = { .data = calloc(1, 1), .size = 0 };
    if (!resp.data) {
        curl_easy_cleanup(curl);
        return NULL;
    }

    struct curl_slist *headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/x-www-form-urlencoded");

    curl_easy_setopt(curl, CURLOPT_URL, "https://accounts.spotify.com/api/token");
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "grant_type=client_credentials");
    curl_easy_setopt(curl, CURLOPT_USERNAME, client_id);
    curl_easy_setopt(curl, CURLOPT_PASSWORD, client_secret);
    curl_easy_setopt(curl, CURLOPT_HTTPAUTH, CURLAUTH_BASIC);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);

    CURLcode res = curl_easy_perform(curl);
    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        fprintf(stderr, "Error en petición de token: %s\n", curl_easy_strerror(res));
        free(resp.data);
        return NULL;
    }

    if (http_code != 200) {
        fprintf(stderr, "Error HTTP %ld al pedir token: %s\n", http_code, resp.data);
        free(resp.data);
        return NULL;
    }

    cJSON *json = cJSON_Parse(resp.data);
    free(resp.data);
    if (!json) {
        fprintf(stderr, "Error al parsear JSON de token\n");
        return NULL;
    }

    const cJSON *token_item = cJSON_GetObjectItemCaseSensitive(json, "access_token");
    char *token_copy = NULL;
    if (cJSON_IsString(token_item) && token_item->valuestring != NULL) {
        token_copy = dup_str(token_item->valuestring);
    } else {
        fprintf(stderr, "Error: access_token no encontrado en respuesta\n");
    }

    cJSON_Delete(json);
    return token_copy;
}

