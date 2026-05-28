CC = gcc
CFLAGS = -Wall -O2 -pthread
LDFLAGS = -lssl -lcrypto

TARGET = proxy_cache
SRC = proxy_cache.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) $(LDFLAGS)

clean:
	rm -f $(TARGET)

