#include "csapp.h"
#include "client.h"
#include "global.h"

int parse_command(char *buf, request_t *req) {
    char cmd[MAX_NAME_LEN] = {0};
    char arg[MAX_NAME_LEN] = {0};
    
    memset(req, 0, sizeof(request_t));
    
    int n = sscanf(buf, "%255s %255s", cmd, arg);
    if (n <= 0) {
        return -1;
    }
    
    if (strcasecmp(cmd, "get") == 0) {
        req->type = GET;
        if (n > 1) {
            strncpy(req->filename, arg, MAX_NAME_LEN - 1);
        }
        return 0;
    } else if (strcasecmp(cmd, "quit") == 0 || strcasecmp(cmd, "exit") == 0) {
        req->type = QUIT;
        return 0;
    } else {
        printf("Unknown command: %s\n", cmd);
        return -1;
    }
}

void send_req(int clientfd, request_t *req) {
    uint32_t net_type = htonl((uint32_t)req->type);
    Rio_writen(clientfd, &net_type, sizeof(uint32_t));
    
    Rio_writen(clientfd, req->filename, MAX_NAME_LEN);
}

void exec_command(int clientfd, request_t *req) {
    if (req->type == QUIT) {
        Close(clientfd);
        exit(0);
    }
    
    send_req(clientfd, req);
    
    switch (req->type) {
        case GET: {
            response_t resp;
            if (Rio_readn(clientfd, &resp, sizeof(response_t)) <= 0) {
                printf("Server disconnected or error reading response.\n");
                return;
            }
            
            status_t status = (status_t)ntohl((uint32_t)resp.status);
            int file_size = ntohl((uint32_t)resp.size);
            
            if (status == OK) {
                // just in case it doesnt already exist
                system("mkdir -p results/client");
                
                char file_path[512];
                snprintf(file_path, sizeof(file_path), "results/client/%s", req->filename);
                
                FILE *fp = fopen(file_path, "wb");
                if (fp == NULL) {
                    printf("Failed to open %s for writing\n", file_path);
                    return; 
                }
                
                printf("Downloading '%s' (%u bytes) to %s...\n", req->filename, file_size, file_path);
                
                uint32_t bytes_received = 0;
                char buf[MAXLINE];
                
                while (bytes_received < file_size) {
                    size_t to_read = file_size - bytes_received;
                    if (to_read > MAXLINE) to_read = MAXLINE;
                    
                    ssize_t n = read(clientfd, buf, to_read);
                    if (n <= 0) {
                        printf("\nConnection dropped during download.\n");
                        break; 
                    }
                    
                    fwrite(buf, 1, n, fp);
                    bytes_received += n;
                }
                fclose(fp);
                
                if (bytes_received == file_size) {
                    printf("Successfully downloaded %s\n", req->filename);
                } else {
                    printf("Download interrupted. Received %u of %u bytes.\n", bytes_received, file_size);
                }
            } else {
                // expecting an error message in case it happened
                printf("Error: %s\n", resp.message);
            }
            break;
        }
        default:
            printf("Command currently not supported by client execution logic.\n");
            break;
    }
}