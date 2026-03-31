#include "csapp.h"
#include "global.h"
#include "server_pool.h"
#include "worker.h"

void sigchld_handler(int sig)
{
    (void)sig;
    child_died = 1;
}

void reap_and_respawn(int listenfd, pid_t *pool_pids)
{
    int status;
    pid_t pid;

    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (pool_pids[i] == pid) {
                printf("worker %d terminated, respawning a new one\n", pid);

                pid_t new_pid = Fork();

                if (new_pid == 0) {
                    worker_loop(listenfd);
                    exit(0);
                }

                pool_pids[i] = new_pid;
                break;
            }
        }
    }
}
