

//same client from the echo tp,will be modified later 

#include "client.h"
#include "global.h"
#include "csapp.h"


int main(int argc, char **argv)
{
    int clientfd, port;
    char *host, buf[MAXLINE];
    rio_t rio;

    if (argc != 3)
    {
        fprintf(stderr, "usage: %s <host> <port>\n", argv[0]);
        exit(0);
    }


    host = argv[1];
    port = get_port(host,atoi(argv[2]));

    clientfd = Open_clientfd(host, port);

    printf("client connected to the FTP server %s on port %d\n",host,port);
    printf("ftp> ");

    Rio_readinitb(&rio, clientfd);

    while (Fgets(buf, MAXLINE, stdin) != NULL)
    {
        request_t req;
        if (parse_command(buf, &req) == 0) {
            exec_command(clientfd, &req);
        }

        printf("ftp> ");
    }
    Close(clientfd);
    exit(0);
}
