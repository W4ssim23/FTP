#include "csapp.h"
#include "global.h"
#include "server_pool.h"
#include <signal.h>

volatile sig_atomic_t server_died = 0;

static void sigchld_handler_lb(int sig);
static void reap_and_respawn_lb(int listenfd, pid_t *server_pids);

int main(int argc, char **argv)
{
    pid_t server_pids[MAX_SERVERS];
    char *args[3] = {"slave_server", "placeholder_port", NULL};

    char port_str[16];

    for (int i = 0; i < MAX_SERVERS; i++)
    {
        snprintf(port_str, sizeof(port_str), "%d", SRV_PORT + i);
        args[1] = port_str;

        pid_t pid = Fork();

        if (pid == 0)
        {
            Execve("./bin/server", args, NULL);
            exit(0);
        }

        server_pids[i] = pid; // port is relative to idx so no need for another array
    }

    int port = LB_PORT;
    if (argc > 1)
    {
        port = atoi(argv[1]);
    }

    int listenfd = Open_listenfd(port);

    Signal(SIGCHLD, sigchld_handler_lb);

    printf("\033[36mLoad balancer is on...\033[0m\n");

    int clientfd, serverTurn = 0;
    while (1)
    {

        clientfd = Accept(listenfd, NULL, NULL);

        if (server_died)
        {
            server_died = 0;
            reap_and_respawn_lb(listenfd, server_pids);
        }

        int req_net; // wont really be used but the client is the one who hands shake first so it can reconnect later
        Rio_readn(clientfd, &req_net, sizeof(int));

        reconnect_resp_t resp;
        resp.mode = htonl(LOAD_BALANCER);
        resp.port = htonl(SRV_PORT + serverTurn);
        Rio_writen(clientfd, &resp, sizeof(reconnect_resp_t));

        serverTurn = (serverTurn + 1) % MAX_SERVERS;
        Close(clientfd);
    }
}

// i ll move them in another step , the files are too messy now so the stay here for the moment
static void sigchld_handler_lb(int sig)
{
    (void)sig;
    server_died = 1;
}

static void reap_and_respawn_lb(int listenfd, pid_t *server_pids)
{
    int status;
    pid_t pid;

    while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
    {
        for (int i = 0; i < MAX_SERVERS; i++)
        {
            if (server_pids[i] == pid)
            {
                printf("\033[35mserver \033[31m%d\033[35m terminated, respawning a new one\033[0m\n", pid);

                pid_t new_pid = Fork();

                if (new_pid == 0)
                {
                    char port_str[16];
                    snprintf(port_str, sizeof(port_str), "%d", SRV_PORT + i);
                    char *args[3] = {"slave_server", port_str, NULL};
                    Close(listenfd); // OOF
                    Execve("./bin/server", args, NULL);
                    exit(0);
                }

                server_pids[i] = new_pid;
                break;
            }
        }
    }
}