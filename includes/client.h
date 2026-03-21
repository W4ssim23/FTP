#ifndef CLIENT_H
#define CLIENT_H

#include "global.h"

int parse_command(char *buf, request_t *req);
void send_req(int clientfd, request_t *req);
void exec_command(int clientfd, request_t *req);

#endif