CC = gcc
CFLAGS = -Wall -pthread -Iinclude
SHA_FLAGS = -lssl -lcrypto
LDFLAGS_SERVER = -lpq -lssl -lcrypto
LDFLAGS_GTK = `pkg-config --cflags --libs gtk+-3.0` -pthread
TARGETS = server client client_gtk

SERVER_SRC_DIR = src/server
CLIENT_SRC_DIR = src/client
UTIL_SRC_DIR = src
INCLUDE_DIR = include

SERVER_OBJS = \
	$(SERVER_SRC_DIR)/server.o \
	$(SERVER_SRC_DIR)/database.o \
	$(SERVER_SRC_DIR)/client_handler.o \
	$(UTIL_SRC_DIR)/utils.o

CLIENT_OBJS = \
	$(CLIENT_SRC_DIR)/client.o \
	$(UTIL_SRC_DIR)/utils.o

CLIENT_GTK_OBJS = \
	$(CLIENT_SRC_DIR)/client_gtk.o \
	$(UTIL_SRC_DIR)/utils.o

.PHONY: all clean cl rebuild run-server run-client run-gtk

all: $(TARGETS)

server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o server $(SERVER_OBJS) $(LDFLAGS_SERVER)

client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o client $(CLIENT_OBJS) $(SHA_FLAGS)

client_gtk: $(CLIENT_GTK_OBJS)
	$(CC) $(CFLAGS) -o client_gtk $(CLIENT_GTK_OBJS) $(LDFLAGS_GTK) $(SHA_FLAGS)

$(SERVER_SRC_DIR)/server.o: $(SERVER_SRC_DIR)/server.c $(INCLUDE_DIR)/common.h $(INCLUDE_DIR)/database.h $(INCLUDE_DIR)/client_handler.h
	$(CC) $(CFLAGS) -c $< -o $@

$(SERVER_SRC_DIR)/database.o: $(SERVER_SRC_DIR)/database.c $(INCLUDE_DIR)/database.h $(INCLUDE_DIR)/common.h
	$(CC) $(CFLAGS) -c $< -o $@

$(SERVER_SRC_DIR)/client_handler.o: $(SERVER_SRC_DIR)/client_handler.c $(INCLUDE_DIR)/client_handler.h $(INCLUDE_DIR)/database.h $(INCLUDE_DIR)/common.h
	$(CC) $(CFLAGS) -c $< -o $@

$(CLIENT_SRC_DIR)/client.o: $(CLIENT_SRC_DIR)/client.c $(INCLUDE_DIR)/common.h $(INCLUDE_DIR)/client.h
	$(CC) $(CFLAGS) -c $< -o $@

$(CLIENT_SRC_DIR)/client_gtk.o: $(CLIENT_SRC_DIR)/client_gtk.c $(INCLUDE_DIR)/common.h $(INCLUDE_DIR)/utils.h
	$(CC) $(CFLAGS) `pkg-config --cflags gtk+-3.0` -c $< -o $@

$(UTIL_SRC_DIR)/utils.o: $(UTIL_SRC_DIR)/utils.c $(INCLUDE_DIR)/common.h $(INCLUDE_DIR)/utils.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGETS)
	rm -f $(SERVER_SRC_DIR)/*.o $(CLIENT_SRC_DIR)/*.o $(UTIL_SRC_DIR)/*.o

cl: clean

rebuild: clean all

run-server: server
	./server

run-client: client
	./client

run-gtk: client_gtk
	./client_gtk
