#include "csapp.h"
#include "global.h"
#include "server_handler.h"
#include "worker.h"

static unsigned long djb2_hash(unsigned char *str);
static int authenticate_user(char *user, char *pass);

void worker_loop(int listenfd)
{
    int connfd;
    socklen_t clientlen;
    struct sockaddr_in clientaddr;
    char client_ip_string[INET_ADDRSTRLEN];
    char client_hostname[MAX_NAME_LEN];

    while (1)
    {
        clientlen = sizeof(clientaddr);

        connfd = accept(listenfd, (SA *)&clientaddr, &clientlen);
        if (connfd < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            unix_error("accept error");
        }

        Getnameinfo((SA *)&clientaddr, clientlen,
                    client_hostname, MAX_NAME_LEN,
                    0, 0, 0);

        int req_net; // we get the clients handshake
        if (Rio_readn(connfd, &req_net, sizeof(int)) <= 0)
        {
            Close(connfd);
            continue;
        }

        // the connect protocol
        //  respond with stand alone + 0 as port so he knows its the same
        reconnect_resp_t resp;
        resp.mode = htonl(STAND_ALONE);
        resp.port = htonl(0);
        Rio_writen(connfd, &resp, sizeof(reconnect_resp_t));

        // the auth protocol
        auth_req_t areq;
        if (Rio_readn(connfd, &areq, sizeof(auth_req_t)) <= 0)
        {
            Close(connfd);
            continue;
        }

        auth_resp_t aresp;
        memset(&aresp, 0, sizeof(auth_resp_t));

        if (authenticate_user(areq.username, areq.password) == 0)
        {
            aresp.status = htonl(OK);
            strncpy(aresp.message, "Authenticated", MAX_NAME_LEN - 1);
            Rio_writen(connfd, &aresp, sizeof(auth_resp_t));
        }
        else
        {
            aresp.status = htonl(ERROR);
            strncpy(aresp.message, "Invalid credentials", MAX_NAME_LEN - 1);
            Rio_writen(connfd, &aresp, sizeof(auth_resp_t));
            Close(connfd);
            continue;
        }

        Inet_ntop(AF_INET, &clientaddr.sin_addr,
                  client_ip_string, INET_ADDRSTRLEN);

        printf("\033[35mworker \033[31m%d\033[35m connected to \033[31m%s\033[35m (\033[31m%s\033[35m)\033[0m\n",
               getpid(), client_hostname, client_ip_string);

        handle_client(connfd);
        Close(connfd);
    }
}

// THIS FUNCTION IS COPIED FROM http://www.cse.yorku.ca/~oz/hash.html
static unsigned long djb2_hash(unsigned char *str)
{
    unsigned long hash = 5381;
    int c;

    while ((c = *str++))
        hash = ((hash << 5) + hash) + c;

    return hash;
}

static int authenticate_user(char *user, char *pass)
{
    FILE *f = fopen("users.txt", "r");
    if (!f)
        return -1;

    unsigned long target_hash = djb2_hash((unsigned char *)pass);
    char f_user[MAX_NAME_LEN];
    unsigned long f_hash;

    while (fscanf(f, "%255s %lu", f_user, &f_hash) == 2)
    {
        if (strcmp(f_user, user) == 0)
        {
            fclose(f);
            if (f_hash == target_hash)
                return 0;
            return -1;
        }
    }
    fclose(f);
    return -1;
}