CC = gcc
CFLAGS = -Wall -Iincludes -Isrc
LDFLAGS = -lpthread

SRC_DIR = src
BIN_DIR = bin

SERVER_SRC = $(SRC_DIR)/server.c $(SRC_DIR)/server_pool.c $(SRC_DIR)/worker.c $(SRC_DIR)/server_cmds.c $(SRC_DIR)/csapp.c
CLIENT_SRC = $(SRC_DIR)/client.c $(SRC_DIR)/client_cmds.c $(SRC_DIR)/csapp.c
LOAD_BALANCER_SRC = $(SRC_DIR)/load_balancer.c $(SRC_DIR)/csapp.c

SERVER_BIN = $(BIN_DIR)/server
CLIENT_BIN = $(BIN_DIR)/client
LOAD_BALANCER_BIN = $(BIN_DIR)/load_balancer


ifndef SERVER_PORT
SERVER_PORT = 2121
endif

ifndef SERVER_ADR
SERVER_ADR = 127.0.0.1
endif

.PHONY: all clean runserver runclient runlb

all: $(SERVER_BIN) $(CLIENT_BIN) $(LOAD_BALANCER_BIN)

$(SERVER_BIN): $(SERVER_SRC)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(CLIENT_BIN): $(CLIENT_SRC)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(LOAD_BALANCER_BIN): $(LOAD_BALANCER_SRC)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

runserver: $(SERVER_BIN)
	@echo "Starting server on port $(SERVER_PORT)..."
	./$(SERVER_BIN) $(SERVER_PORT)

runclient: $(CLIENT_BIN)
	@echo "Starting Client..."
	./$(CLIENT_BIN) $(SERVER_ADR) $(SERVER_PORT)

runlb: $(LOAD_BALANCER_BIN) $(SERVER_BIN)
	@echo "Starting Load Balancer..."
	./$(LOAD_BALANCER_BIN) $(SERVER_PORT)

clean:
	rm -rf $(BIN_DIR)
	rm -f *.o
