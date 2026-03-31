#include "csapp.h"
#include "client_cmds.h"
#include "global.h"

static int prepare_get_request(request_t *req, char *temp_path);
static int prepare_put_request(request_t *req);
static void handle_get_response(int *clientfd, request_t *req, response_t *resp, conn_ctx_t *ctx, char *temp_path);
static void handle_put_response(int *clientfd, request_t *req, response_t *resp);
static void handle_ls_response(int clientfd, response_t *resp);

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
            printf("\033[35mUsage: cd \033[32m<path>\033[0m\n");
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
            printf("\033[35mUsage: mkdir \033[32m<path>\033[0m\n");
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
            printf("\033[35mUsage: rm \033[32m<path>\033[0m\n");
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
        printf("\033[31mUnknown command: %s\033[0m\n", cmd);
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
    char temp_path[MAX_PATH_LEN] = {0};
    response_t resp;

    if (req->type == QUIT)
    {
        Close(*clientfd);
        exit(0);
    }

    if (req->type == GET)
    {
        if (prepare_get_request(req, temp_path) < 0)
            return;
    }
    else if (req->type == PUT)
    {
        if (prepare_put_request(req) < 0)
            return;
    }

    send_req(*clientfd, req);
    receive_res(*clientfd, &resp);

    if (resp.status != OK)
    {
        printf("\033[35mError: \033[31m%s\033[0m\n", resp.message);
        return;
    }

    switch (req->type)
    {
    case GET:
        handle_get_response(clientfd, req, &resp, ctx, temp_path);
        break;

    case PUT:
        handle_put_response(clientfd, req, &resp);
        break;

    case LS:
        handle_ls_response(*clientfd, &resp);
        break;

    case PWD:
    case CD:
    case MKDIR:
    case RM:
        printf("%s\n", resp.message);
        break;

    default:
        printf("\033[31mCommand currently not supported.\033[0m\n");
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

        Rio_writen(clientfd, &req_net, sizeof(int));
        reconnect_resp_t dummy;
        Rio_readn(clientfd, &dummy, sizeof(reconnect_resp_t));
    }

    return clientfd;
}

int get_authenticated(int clientfd, conn_ctx_t *ctx)
{
    auth_req_t req;
    memset(&req, 0, sizeof(auth_req_t));

    if (ctx->username[0] == '\0')
    {
        printf("\033[35mUsername: \033[0m");
        fflush(stdout);
        if (fgets(req.username, MAX_NAME_LEN, stdin) == NULL)
            return -1;
        req.username[strcspn(req.username, "\n")] = 0;

        printf("\033[35mPassword: \033[0m");
        fflush(stdout);
        if (fgets(req.password, MAX_NAME_LEN, stdin) == NULL)
            return -1;
        req.password[strcspn(req.password, "\n")] = 0;

        strncpy(ctx->username, req.username, MAX_NAME_LEN);
        strncpy(ctx->password, req.password, MAX_NAME_LEN);
    }
    else
    {
        strncpy(req.username, ctx->username, MAX_NAME_LEN);
        strncpy(req.password, ctx->password, MAX_NAME_LEN);
    }

    Rio_writen(clientfd, &req, sizeof(auth_req_t));

    auth_resp_t resp;
    if (rio_readn(clientfd, &resp, sizeof(auth_resp_t)) <= 0)
        return -1;

    status_t c_status = (status_t)ntohl((uint32_t)resp.status);
    if (c_status == OK)
    {
        printf("\033[32mAuthenticated successfully.\033[0m\n");
        return 0;
    }
    else
    {
        printf("\033[31mAuthentication failed: %s\033[0m\n", resp.message);
        return -1;
    }
}

static int prepare_get_request(request_t *req, char *temp_path)
{
    system("mkdir -p results/client");
    get_offset(temp_path, req);
    return 0;
}

static int prepare_put_request(request_t *req)
{
    char file_path[MAX_PATH_LEN];
    struct stat st;

    snprintf(file_path, MAX_PATH_LEN, "results/client/%s", req->filename);

    if (stat(file_path, &st) < 0)
    {
        printf("\033[35mFile not found: \033[32m%s\033[0m\n", file_path);
        return -1;
    }

    req->offset = (int)st.st_size;
    return 0;
}

static void handle_get_response(int *clientfd, request_t *req, response_t *resp, conn_ctx_t *ctx, char *temp_path)
{
    int remaining_size = resp->size;

    char file_path[MAX_PATH_LEN];
    snprintf(file_path, MAX_PATH_LEN, "results/client/%s", req->filename);

    FILE *fp;
    if (req->offset > 0)
        fp = fopen(file_path, "ab");
    else
        fp = fopen(file_path, "wb");

    if (fp == NULL)
    {
        printf("\033[35mFailed to open \033[31m%s\033[35m for writing\033[0m\n", file_path);
        return;
    }

    FILE *tfp = fopen(temp_path, "a");
    if (tfp)
        fclose(tfp);
    else
        printf("\033[35mFailed to create temp marker, interrupted download may not resume later.\033[0m\n");

    printf("\033[35mDownloading \033[32m'%s'\033[35m (\033[31m%d\033[35m bytes remaining, starting offset: \033[31m%d\033[35m)...\033[0m\n",
           req->filename, remaining_size, req->offset);

    int bytes_received = 0;
    char buf[MAXLINE];

    while (bytes_received < remaining_size)
    {
        size_t to_read = remaining_size - bytes_received;
        if (to_read > MAXLINE)
            to_read = MAXLINE;

        ssize_t n = rio_readn(*clientfd, buf, to_read);
        if (n <= 0)
        {
            printf("\n\033[35mConnection dropped ...\033[0m\n");
            fclose(fp);

            if (ctx != NULL)
            {
                Close(*clientfd);
                printf("\033[35mTrying to reconnect via \033[31m%s\033[35m:\033[31m%d\033[35m ...\033[0m\n", ctx->host, ctx->port);

                req->offset += bytes_received;
                *clientfd = get_worker(ctx);

                if (*clientfd < 0 || get_authenticated(*clientfd, ctx) < 0)
                {
                    printf("\033[31mReconnect failed. Download interrupted.\033[0m\n");
                    printf("\033[35mDownload interrupted at %d bytes.\033[0m\n", req->offset);
                    exit(0);
                }

                printf("\033[35mReconnected. Resuming download from offset \033[31m%d\033[35m ...\033[0m\n", req->offset);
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
        printf("\033[32mSuccessfully downloaded \033[31m%s\033[0m\n", req->filename);
        remove(temp_path);
    }
    else
    {
        printf("\033[35mDownload interrupted. Received \033[31m%d of %d\033[35m bytes.\033[0m\n", bytes_received, remaining_size);
    }
}

static void handle_put_response(int *clientfd, request_t *req, response_t *resp)
{
    char file_path[MAX_PATH_LEN];
    snprintf(file_path, MAX_PATH_LEN, "results/client/%s", req->filename);

    int fd = open(file_path, O_RDONLY);
    if (fd < 0)
    {
        printf("\033[35mFailed to open local file \033[31m%s\033[0m\n", file_path);
        return;
    }

    printf("\033[35mUploading \033[31m'%s'\033[35m (\033[31m%d\033[35m bytes)...\033[0m\n", req->filename, resp->size);

    char buf[MAXLINE];
    ssize_t n;
    while ((n = read(fd, buf, MAXLINE)) > 0)
    {
        Rio_writen(*clientfd, buf, n);
    }

    close(fd);
    printf("\033[32mSuccessfully uploaded %s\033[0m\n", req->filename);
}

static void handle_ls_response(int clientfd, response_t *resp)
{
    if (resp->size <= 0)
    {
        printf("(empty)\n");
        return;
    }

    char *listing = malloc(resp->size + 1);
    if (!listing)
        return;

    Rio_readn(clientfd, listing, resp->size);
    listing[resp->size] = '\0';
    printf("%s", listing);
    free(listing);
}
