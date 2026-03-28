#include "csapp.h"
#include "client.h"
#include "global.h"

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

static int receive_res(int clientfd, response_t *resp)
{
    if (Rio_readn(clientfd, resp, sizeof(response_t)) <= 0)
    {
        printf("Server disconnected or error reading response.\n");
        return -1;
    }
    return 0;
}

static void get_offset(char *temp_path, request_t *req)
{
    snprintf(temp_path, MAX_PATH_LEN, "results/client/.__temp_%s__ftp", req->filename);
    FILE *tfp = fopen(temp_path, "r");
    if (tfp)
    {
        if (fscanf(tfp, "%d", &req->offset) != 1)
        {
            req->offset = 0;
        }
        fclose(tfp);
    }
    else
    {
        req->offset = 0;
    }
}

void exec_command(int clientfd, request_t *req)
{
    char temp_path[MAX_PATH_LEN];
    response_t resp;

    if (req->type == QUIT)
    {
        Close(clientfd);
        exit(0);
    }

    if (req->type == GET)
        get_offset(temp_path, req);

    send_req(clientfd, req);

    if (receive_res(clientfd, &resp) < 0)
        return;

    status_t status = (status_t)ntohl((uint32_t)resp.status);
    if (status != OK)
    {
        printf("Error: %s\n", resp.message);
        return;
    }

    switch (req->type)
    {
    case GET:
    {
        int remaining_size = (int)ntohl((uint32_t)resp.size);

        // just in case it doesnt already exist
        system("mkdir -p results/client");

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

        printf("Downloading '%s' (%u bytes remaining, starting offset: %u)...\n", req->filename, remaining_size, req->offset);

        uint32_t bytes_received = 0;
        char buf[MAXLINE];

        FILE *tfp = fopen(temp_path, "w");

        while (bytes_received < remaining_size)
        {
            size_t to_read = remaining_size - bytes_received;
            if (to_read > MAXLINE)
                to_read = MAXLINE;

            ssize_t n = Rio_readn(clientfd, buf, to_read);
            if (n <= 0)
            {
                printf("\nConnection dropped during download.\n");
                break;
            }

            fwrite(buf, 1, n, fp);
            fflush(fp);
            bytes_received += n;

            if (tfp)
            {
                rewind(tfp);
                fprintf(tfp, "%d\n", req->offset + bytes_received);
                fflush(tfp);
            }
        }
        if (tfp)
            fclose(tfp);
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
    default:
        printf("Command currently not supported.\n");
        break;
    }
}