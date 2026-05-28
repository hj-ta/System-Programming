CC = gcc
CFLAGS = -Wall
TARGET = proxy_cache
SRC = proxy_cache.c

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) -lssl -lcrypto

clean:
	rm -f $(TARGET)

