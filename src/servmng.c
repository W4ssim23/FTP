

//initial core was taking from the echo tp then got modified 

#include "csapp.h"
#include "server_handler.h"
#include "global.h"
#include "worker.h"
#include "server.h"

pid_t pool_pids[MAX_CLIENTS];

// a signal to know that the a worker died
volatile sig_atomic_t child_died = 0;

int main(int argc, char **argv)
{
    int listenfd, port;

    if (argc != 2) {
        fprintf(stderr, "usage: %s <port>\n", argv[0]);
        exit(1);
    }

    port = atoi(argv[1]);
    listenfd = Open_listenfd(port);

    Signal(SIGCHLD, sigchld_handler);

    // pool
    for (int i = 0; i < MAX_CLIENTS; i++) {
        pid_t pid = Fork();

        if (pid == 0) {
            worker_loop(listenfd);
            exit(0);
        }

        pool_pids[i] = pid;
    }


    while (1) { // might have a race condition but will be treated later
        if (child_died) {
            child_died = 0;
            reap_and_respawn(listenfd, pool_pids);
        }
        pause();
    }

    Close(listenfd);
    return 0;
}