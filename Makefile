CC = gcc
CFLAGS = -Wall -Iincludes -Isrc
LDFLAGS = -lpthread

SRC_DIR = src
BIN_DIR = bin

SERVER_SRC = $(SRC_DIR)/servmng.c $(SRC_DIR)/server.c $(SRC_DIR)/worker.c $(SRC_DIR)/server_handler.c $(SRC_DIR)/csapp.c
CLIENT_SRC = $(SRC_DIR)/clientmng.c $(SRC_DIR)/client.c $(SRC_DIR)/csapp.c

SERVER_BIN = $(BIN_DIR)/server
CLIENT_BIN = $(BIN_DIR)/client


ifndef SERVER_PORT
SERVER_PORT = 2121
endif

ifndef SERVER_ADR
SERVER_ADR = 127.0.0.1
endif

.PHONY: all clean runserver runclient

all: $(SERVER_BIN) $(CLIENT_BIN)

$(SERVER_BIN): $(SERVER_SRC)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(CLIENT_BIN): $(CLIENT_SRC)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

runserver: all
	@echo "Starting server on port $(SERVER_PORT)..."
	./$(SERVER_BIN) $(SERVER_PORT)

runclient: all
	@echo "Starting Client..."
	./$(CLIENT_BIN) $(SERVER_ADR) $(SERVER_PORT)

clean:
	rm -rf $(BIN_DIR)/*
	rm -f *.o
