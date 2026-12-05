CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -g
LIBS = -lcurl -lsqlite3 -lcjson

TARGET = spotify_worker
SRCS = src/main.c src/auth.c src/spotify.c src/db.c

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)

clean: 
	rm -f $(TARGET)

.PHONY: all clean

