#include "csapp.h"
#include "global.h"
#include "server_handler.h"
#include "worker.h"

void worker_loop(int listenfd)
{
    int connfd;
    socklen_t clientlen;
    struct sockaddr_in clientaddr;
    char client_ip_string[INET_ADDRSTRLEN];
    char client_hostname[MAX_NAME_LEN];

    while (1) {
        clientlen = sizeof(clientaddr);

        connfd = accept(listenfd, (SA *)&clientaddr, &clientlen);
        if (connfd < 0) {
            if (errno == EINTR) {
                continue;
            }
            unix_error("accept error");
        }

        Getnameinfo((SA *)&clientaddr, clientlen,
                    client_hostname, MAX_NAME_LEN,
                    0, 0, 0);


        int req_net; // we get the clients handshake
        if (Rio_readn(connfd, &req_net, sizeof(int)) <= 0) {
            Close(connfd);
            continue;
        }

        // respond with stand alone + 0 as port so he knows its the same
        reconnect_resp_t resp;
        resp.mode = htonl(STAND_ALONE);
        resp.port = htonl(0); 
        Rio_writen(connfd, &resp, sizeof(reconnect_resp_t));

        Inet_ntop(AF_INET, &clientaddr.sin_addr,
                  client_ip_string, INET_ADDRSTRLEN);

        printf("worker %d connected to %s (%s)\n",
               getpid(), client_hostname, client_ip_string);

        handle_client(connfd);
        Close(connfd);
    }
}

