CC = gcc
CFLAGS = -Wall -O2
TARGET = proxy_cache
OBJS = proxy_cache.c

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) -lssl -lcrypto

clean:
	rm -f $(TARGET) *.o cache.txt
	rm -rf ~/cache ~/logfile

