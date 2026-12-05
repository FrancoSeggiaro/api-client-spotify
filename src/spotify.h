/* src/spotify.h */
#ifndef SPOTIFY_H
#define SPOTIFY_H

typedef struct {
	char *title;
	char *raw_json;
} SpotifyTrack;

/* Consulta GET /v1/tracks/{track_id}.
 * Libera los campos internos con spotify_track_free(). */

int spotify_fetch_track(const char *access_token, const char *track_id, SpotifyTrack *out);
void spotify_track_free(SpotifyTrack *track);

#endif

