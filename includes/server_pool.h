#ifndef SERVER_H
#define SERVER_H

#include "csapp.h"

extern volatile sig_atomic_t child_died;

void sigchld_handler(int sig);
void reap_and_respawn(int listenfd, pid_t *pool_pids);

#endif