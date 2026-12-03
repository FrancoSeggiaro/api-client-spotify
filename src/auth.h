/* src/auth.h */
#ifndef AUTH_H
#define AUTH_h

/* Obtinene un access_token usando SPOTIFY_CLIENT_ID y SPOTIFY_CLIENT_SECRET.
 * Retorna un string recien asignado (usa free()) o NULL en caso de error. */

char *spotify_get_access_token(void);

#endif
