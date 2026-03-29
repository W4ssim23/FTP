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
    {
        system("mkdir -p results/client"); // asure it exists
        get_offset(temp_path, req);
    }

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

            ssize_t n = Rio_readn(clientfd, buf, to_read);
            if (n <= 0)
            {
                printf("\nConnection dropped ...\n");
                printf("Trying to reconnect ...\n");
                // the server side problem fix function here, else break
                break;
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
    default:
        printf("Command currently not supported.\n");
        break;
    }
}


//this function might look weird , but the reason is that it implements 
// a protocol that allows backward compatibility , so the client now can 
// connect to either a load balancer -> get worker from a slave
// or directly to a server -> get a worker
// worker by default will send the enum : STAND_ALONE
// load balancer will send the enum : LOAD_BALANCER
// if the client gets the LOAD_BALANCER , it will ask for a worker and ignore its STAND_ALONE
// if the client gets the STAND_ALONE , it will use it directly
// hhhh :D
int get_worker(char *host, int *port) {
    int clientfd = Open_clientfd(host, *port);
    
    int server_type_net;
    Rio_readn(clientfd, &server_type_net, sizeof(int));
    int server_type = ntohl(server_type_net);

    if (server_type == LOAD_BALANCER) {
        int new_port_net;
        Rio_readn(clientfd, &new_port_net, sizeof(int));
        Close(clientfd);
        
        *port = ntohl(new_port_net);
        clientfd = Open_clientfd(host, *port);
        
        int dummy_type;
        Rio_readn(clientfd, &dummy_type, sizeof(int)); // Read STAND_ALONE and discard
    }
    
    return clientfd;
}