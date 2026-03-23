#include "csapp.h"
#include "server_handler.h"
#include "global.h"
#include <sys/stat.h>
#include <fcntl.h>

void handle_get(int connfd, char *filename) {
    response_t resp;
    memset(&resp, 0, sizeof(response_t));
    
    // just for security 
    // since i dont want the client to get access to non authorised files 
    // now it will just send files that are present in the working directory
    // of the server (now its results/server but i will try to make it more dynamic later)
    // so i just check if he is truing to change the directory and rejects the request direaclty
    // AS I SAID THIS IS ONLY FOR NOW I WILL CHANGE IT LATER :D
    if (strchr(filename, '/') != NULL || strchr(filename, '\\') != NULL || strstr(filename, "..") != NULL) {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "Invalid filename: directories not allowed", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(response_t));
        return;
    }
    
    system("mkdir -p results/server");
    
    char filepath[512];
    snprintf(filepath, sizeof(filepath), "results/server/%s", filename);
    
    int fd = open(filepath, O_RDONLY);
    if (fd < 0) {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "File not found or access denied", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(response_t));
        return;
    }
    
    struct stat sbuf;
    if (fstat(fd, &sbuf) < 0) {
        close(fd);
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "Server error during stat", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(response_t));
        return;
    }
    
    resp.status = (status_t)htonl((uint32_t)OK);
    resp.size = htonl((uint32_t)sbuf.st_size);
    strncpy(resp.message, "OK", MAX_NAME_LEN - 1);
    
    // response
    Rio_writen(connfd, &resp, sizeof(response_t));
    
    // stream
    char buf[MAXLINE];
    ssize_t n;
    while ((n = read(fd, buf, MAXLINE)) > 0) {
        Rio_writen(connfd, buf, n);
    }
    close(fd);
}

void handle_client(int connfd) {
    uint32_t net_type;
    
    while (1) {
        if (Rio_readn(connfd, &net_type, sizeof(uint32_t)) <= 0) {
            break; 
        }
        
        typereq_t type = (typereq_t)ntohl(net_type);
        char filename[MAX_NAME_LEN];
        memset(filename, 0, MAX_NAME_LEN);
        
        if (type == QUIT) {
            break;
        }
        
        if (type == GET || type == PUT || type == CD) {
            if (Rio_readn(connfd, filename, MAX_NAME_LEN) <= 0) {
                break;
            }
        }
        
        switch (type) {
            case GET:
                handle_get(connfd, filename);
                break;
            default: {
                response_t resp;
                memset(&resp, 0, sizeof(response_t));
                resp.status = (status_t)htonl((uint32_t)ERROR);
                resp.size = htonl(0);
                strncpy(resp.message, "Command not supported by server", MAX_NAME_LEN - 1);
                Rio_writen(connfd, &resp, sizeof(response_t));
                break;
            }
        }
    }
}