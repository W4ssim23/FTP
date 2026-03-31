#ifndef CLIENT_H
#define CLIENT_H

#include "global.h"

int parse_command(char *buf, request_t *req);
void exec_command(int *clientfd, request_t *req, conn_ctx_t *ctx);
int get_worker(conn_ctx_t *ctx);
int get_authenticated(int clientfd, conn_ctx_t *ctx);

#endif