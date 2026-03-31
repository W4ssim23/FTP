#include "client_cmds.h"
#include "global.h"
#include "csapp.h"

static void exit_handler(int sig) // not the safest but wont matter
{
    (void)sig;
    fprintf(stderr, " \033[35mLogin off server...\033[0m \n");
    exit(0);
}

int main(int argc, char **argv)
{
    int clientfd;
    char *host, buf[MAXLINE];
    rio_t rio;

    if (argc != 3)
    {
        fprintf(stderr, "\033[35musage: %s \033[31m<host> <port>\033[0m\n", argv[0]);
        exit(0);
    }

    host = argv[1];

    conn_ctx_t ctx;
    memset(&ctx, 0, sizeof(conn_ctx_t));
    ctx.host = host;
    ctx.lb_port = atoi(argv[2]);
    ctx.port = ctx.lb_port;

    clientfd = get_worker(&ctx);
    if (clientfd < 0)
    {
        fprintf(stderr, "\033[31mFailed to connect to load balancer.\033[0m\n");
        exit(1);
    }

    if (get_authenticated(clientfd, &ctx) < 0)
    {
        exit(1);
    }

    printf("\033[35mclient connected to the FTP server\033[31m %s\033[35m on port\033[31m %d\033[0m\n", host, ctx.port);
    printf("\033[36mftp> \033[0m");

    Rio_readinitb(&rio, clientfd);

    Signal(SIGINT, exit_handler);

    while (Fgets(buf, MAXLINE, stdin) != NULL)
    {
        request_t req;
        if (parse_command(buf, &req) == 0)
        {
            exec_command(&clientfd, &req, &ctx);
        }

        printf("\033[36mftp> \033[0m");
    }
    Close(clientfd);
    exit(0);
}