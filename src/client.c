#include "csapp.h"
#include "client.h"
#include "global.h"

// to do : design the switch case with handler_case

int parse_command(char *buf, request_t *req)
{
    char cmd[MAX_NAME_LEN] = {0};
    char arg[MAX_NAME_LEN] = {0};

    memset(req, 0, sizeof(request_t));

    int n = sscanf(buf, "%255s %255s", cmd, arg);
    if (n <= 0)
    {
        return -1;
    }

    if (strcasecmp(cmd, "get") == 0)
    {
        req->type = GET;
        if (n > 1)
        {
            strncpy(req->filename, arg, MAX_NAME_LEN - 1);
        }
        return 0;
    }
    else if (strcasecmp(cmd, "put") == 0)
    {
        req->type = PUT;
        if (n > 1)
        {
            strncpy(req->filename, arg, MAX_NAME_LEN - 1);
        }
        return 0;
    }
    else if (strcasecmp(cmd, "pwd") == 0)
    {
        req->type = PWD;
        return 0;
    }
    else if (strcasecmp(cmd, "ls") == 0)
    {
        req->type = LS;
        return 0;
    }
    else if (strcasecmp(cmd, "cd") == 0)
    {
        req->type = CD;
        if (n > 1)
            strncpy(req->filename, arg, MAX_NAME_LEN - 1);
        else
        {
            printf("Usage: cd <path>\n");
            return -1;
        }
        return 0;
    }
    else if (strcasecmp(cmd, "mkdir") == 0)
    {
        req->type = MKDIR;
        if (n > 1)
            strncpy(req->filename, arg, MAX_NAME_LEN - 1);
        else
        {
            printf("Usage: mkdir <path>\n");
            return -1;
        }
        return 0;
    }
    else if (strcasecmp(cmd, "rm") == 0)
    {
        req->type = RM;
        if (n > 1)
            strncpy(req->filename, arg, MAX_NAME_LEN - 1);
        else
        {
            printf("Usage: rm <path>\n");
            return -1;
        }
        return 0;
    }
    else if (strcasecmp(cmd, "quit") == 0 || strcasecmp(cmd, "exit") == 0 || strcasecmp(cmd, "bye") == 0)
    {
        req->type = QUIT;
        return 0;
    }
    else
    {
        printf("Unknown command: %s\n", cmd);
        return -1;
    }
}

static void send_req(int clientfd, request_t *req)
{
    request_t net_req = *req;
    net_req.type = (typereq_t)htonl((uint32_t)req->type);
    net_req.offset = (int)htonl((uint32_t)req->offset);
    Rio_writen(clientfd, &net_req, sizeof(request_t));
}

static void receive_res(int clientfd, response_t *resp)
{
    Rio_readn(clientfd, resp, sizeof(response_t));
    resp->size = (int)ntohl((uint32_t)resp->size);
    resp->status = (status_t)ntohl((uint32_t)resp->status);
}

static void get_offset(char *temp_path, request_t *req)
{
    char file_path[MAX_PATH_LEN];
    struct stat st;

    snprintf(temp_path, MAX_PATH_LEN, "results/client/.__temp_%s__ftp", req->filename);
    snprintf(file_path, MAX_PATH_LEN, "results/client/%s", req->filename);

    if (access(temp_path, F_OK) == 0)
    {
        if (stat(file_path, &st) == 0)
            req->offset = (int)st.st_size;
        else
            req->offset = 0;
    }
    else
    {
        req->offset = 0;
    }
}

void exec_command(int *clientfd, request_t *req, conn_ctx_t *ctx)
{
    char temp_path[MAX_PATH_LEN];
    response_t resp;

    if (req->type == QUIT)
    {
        Close(*clientfd);
        exit(0);
    }

    if (req->type == GET)
    {
        system("mkdir -p results/client"); // asure it exists
        get_offset(temp_path, req);
    }

    if (req->type == PUT)
    {
        char file_path[MAX_PATH_LEN];
        struct stat st;

        snprintf(file_path, MAX_PATH_LEN, "results/client/%s", req->filename);

        if (stat(file_path, &st) < 0)
        {
            printf("File not found: %s\n", file_path);
            return;
        }

        req->offset = (int)st.st_size;
    }

    send_req(*clientfd, req);

    receive_res(*clientfd, &resp);

    if (resp.status != OK)
    {
        printf("Error: %s\n", resp.message);
        return;
    }

    switch (req->type)
    {
    case GET:
    {
        int remaining_size = resp.size;

        char file_path[MAX_PATH_LEN];
        snprintf(file_path, MAX_PATH_LEN, "results/client/%s", req->filename);

        FILE *fp;
        if (req->offset > 0)
        {
            fp = fopen(file_path, "ab");
        }
        else
        {
            fp = fopen(file_path, "wb");
        }

        if (fp == NULL)
        {
            printf("Failed to open %s for writing\n", file_path);
            return;
        }

        FILE *tfp = fopen(temp_path, "a");
        if (tfp)
            fclose(tfp);
        else
            printf("Failed to create temp marker, interrupted download may not resume later.\n");

        printf("Downloading '%s' (%u bytes remaining, starting offset: %u)...\n", req->filename, remaining_size, req->offset);

        uint32_t bytes_received = 0;
        char buf[MAXLINE];

        while (bytes_received < remaining_size)
        {
            size_t to_read = remaining_size - bytes_received;
            if (to_read > MAXLINE)
                to_read = MAXLINE;

            ssize_t n = rio_readn(*clientfd, buf, to_read);
            if (n <= 0)
            {
                printf("\nConnection dropped ...\n");
                fclose(fp);

                if (ctx != NULL)
                {
                    Close(*clientfd);
                    printf("Trying to reconnect via %s:%d ...\n", ctx->host, ctx->port);

                    // update offset to what wehave received so far
                    req->offset += (int)bytes_received;
                    *clientfd = get_worker(ctx);
                    if (*clientfd < 0)
                    {
                        printf("Reconnect failed. Download interrupted.\n");
                        printf("download interrupted at %d bytes.\n", req->offset);
                        exit(0);
                    }

                    printf("Reconnected. Resuming download from offset %d ...\n", req->offset);
                    exec_command(clientfd, req, ctx);
                }
                return;
            }

            fwrite(buf, 1, n, fp);
            fflush(fp);
            bytes_received += n;
        }

        fclose(fp);

        if (bytes_received == remaining_size)
        {
            printf("Successfully downloaded %s\n", req->filename);
            remove(temp_path);
        }
        else
        {
            printf("Download interrupted. Received %u of %u bytes.\n", bytes_received, remaining_size);
        }

        break;
    }
    case PUT:
        char file_path[MAX_PATH_LEN];
        snprintf(file_path, MAX_PATH_LEN, "results/client/%s", req->filename);

        int fd = open(file_path, O_RDONLY);
        if (fd < 0)
        {
            printf("Failed to open local file %s\n", file_path);
            return;
        }

        printf("Uploading '%s' (%d bytes)...\n", req->filename, resp.size);

        char buf[MAXLINE];
        ssize_t n;
        while ((n = read(fd, buf, MAXLINE)) > 0)
        {
            Rio_writen(*clientfd, buf, n);
        }

        close(fd);
        printf("Successfully uploaded %s\n", req->filename);
        break;
    case PWD:
    case CD:
    case MKDIR:
    case RM:
        printf("%s\n", resp.message);
        break;
    case LS:
    {
        if (resp.size <= 0)
        {
            printf("(empty)\n");
            break;
        }
        char *listing = malloc(resp.size + 1);
        if (!listing)
        {
            printf("Out of memory\n");
            break;
        }
        Rio_readn(*clientfd, listing, resp.size);
        listing[resp.size] = '\0';
        printf("%s", listing);
        free(listing);
        break;
    }
    default:
        printf("Command currently not supported.\n");
        break;
    }
}

// get_worker: sends a RECONNECT handshake to whoever is listening at ctx->host:ctx->lb_port
// (either a load balancer or a standalone server — both speak the same protocol now).
// - LB replies LOAD_BALANCER + new_port  -> we connect to the new port and handshake again
// - server replies STAND_ALONE + 0       -> we are already connected to the right worker
// updates ctx->port to the final worker port and returns the open fd to the worker.
int get_worker(conn_ctx_t *ctx)
{
    int clientfd = Open_clientfd(ctx->host, ctx->lb_port);
    if (clientfd < 0)
        return -1;

    // send RECONNECT request
    int req_net = htonl(RECONNECT);
    Rio_writen(clientfd, &req_net, sizeof(int));

    reconnect_resp_t resp;
    Rio_readn(clientfd, &resp, sizeof(reconnect_resp_t));
    cnx_t mode = (cnx_t)ntohl((uint32_t)resp.mode);

    if (mode == LOAD_BALANCER)
    {
        int new_port = ntohl(resp.port);
        Close(clientfd);
        ctx->port = new_port;

        clientfd = Open_clientfd(ctx->host, ctx->port);
        if (clientfd < 0)
            return -1;

        // send RECONNECT handshake to the worker and ignore it
        Rio_writen(clientfd, &req_net, sizeof(int));
        reconnect_resp_t dummy;
        Rio_readn(clientfd, &dummy, sizeof(reconnect_resp_t));
    }

    return clientfd;
}