

//same client from the echo tp,will be modified later 

#include "client.h"
#include "global.h"
#include "csapp.h"


int main(int argc, char **argv)
{
    int clientfd;
    char *host, buf[MAXLINE];
    rio_t rio;

    if (argc != 3)
    {
        fprintf(stderr, "usage: %s <host> <port>\n", argv[0]);
        exit(0);
    }


    host = argv[1];

    conn_ctx_t ctx;
    ctx.host = host;
    ctx.lb_port = atoi(argv[2]);
    ctx.port = ctx.lb_port;

    clientfd = get_worker(&ctx);

    printf("client connected to the FTP server %s on port %d\n", host, ctx.port);
    printf("ftp> ");

    Rio_readinitb(&rio, clientfd);

    while (Fgets(buf, MAXLINE, stdin) != NULL)
    {
        request_t req;
        if (parse_command(buf, &req) == 0) {
            exec_command(&clientfd, &req, &ctx);
        }

        printf("ftp> ");
    }
    Close(clientfd);
    exit(0);
}
