CC = gcc
CFLAGS = -Wall -O2
LDFLAGS = -lssl -lcrypto

TARGET = proxy_cache
SRC = proxy_sync.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) $(LDFLAGS)

clean:
	rm -f $(TARGET)
