# api-client-spotify

Simple API client worker for consuming the Spotify Web API and persisting track metadata into an SQL database.

---

# Objective

The goal of this project is to build a worker application capable of:

* Consuming an external public/authenticated API,
* Processing JSON responses,
* Storing track and artist metadata persistently in an SQL database.

The assigned provider for this implementation is Spotify.
The project aims to emulate a lightweight "second brain" persistence system capable of aggregating heterogeneous external music data sources under a common storage model.

---

# API Contract
## Provider

Spotify Web API (Tracks Endpoint).

## Endpoint
HTTP

GET https://api.spotify.com/v1/tracks/{id}

Where {id} represents the unique Spotify Track ID

# Note on Authentication: 
Spotify requires an Authorization: Bearer {token} header. 

The worker must handle a preliminary Client Credentials flow ([https://accounts.spotify.com/api/token](https://accounts.spotify.com/api/token)) 
to fetch a temporary access token before querying metadata.

Expected API Response
The API returns JSON metadata describing the requested song, its main artist, album, and popularity metrics.

Example response (abbreviated):

{
  "id": "4PTG3Z6ehGkBFm3T0YwG36",
  "name": "The Less I Know The Better",
  "popularity": 87,
  "duration_ms": 216320,
  "explicit": false,
  "artists": [
    {
      "name": "Tame Impala",
      "id": "5uS7Zg1Z7hZ7j7Z"
    }
  ],
  "album": {
    "name": "Currents",
    "release_date": "2015-07-17"
  },
  "external_urls": {
    "spotify": "https://open.spotify.com/track/4PTG3Z6ehGkBFm3T0YwG36"
  }
}

# Persistence Model

The worker stores data using the following SQL schema:

```sql
CREATE TABLE IF NOT EXISTS assets (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    asset_uri TEXT UNIQUE NOT NULL,
    title TEXT,
    entity TEXT NOT NULL,
    provider TEXT NOT NULL,
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    updated_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    meta_payload TEXT
);

CREATE TABLE IF NOT EXISTS assets_history (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    asset_id INTEGER NOT NULL,
    changed_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    history_payload TEXT NOT NULL,
    FOREIGN KEY (asset_id) REFERENCES assets (id) ON DELETE CASCADE
);
```

# Stored Fields

| Field        | Description                          |
| ------------ | ------------------------------------ |
| asset_uri    | The standard Spotify URI or web URL  |
| title        | Name of the track                    |
| entity       | Logical entity type                  |
| provider     | Data provider (`spotify`)            |
| meta_payload | Raw JSON payload returned by the API |

---

# Historical Snapshots

Spotify tracks frequently change their popularity index or metadata over time. 
When an existing track is re-scanned and an update occurs:

* The current row in assets updates its meta_payload and updated_at timestamp.

* The previous JSON state is pushed into assets_history. This allows tracking a song's popularity trends or metadata evolution over time.

---

# Planned Architecture

The application workflow for this worker is:

* Auth Check: Authenticate using Client Credentials via curl or native sockets to retrieve the OAuth token.
* Input: Receive a Spotify Track ID as input.
* Request: Perform an HTTP GET request to the Spotify API passing the Bearer token.
* Parse: Receive and parse the JSON response using the C JSON library.
* Map: Extract the track name for the title field and build the generic asset row.
* Persist: Store or update the resource in the SQLite database, handling historical snapshots if data has changed.

---

# Technologies

* C
* libcurl (for HTTPS requests, including OAuth flow)
* JSON parser
* SQLite

---

# Current Status

Current repository status:

* repository initialized,
* API contract defined,
* database schema defined,
* persistence model documented,
* architecture under development.

Implementation is currently in progress.

---

# Notes

This project is intended for educational purposes.

The worker acts only as a consumer of public information and does not modify Wikipedia content.
