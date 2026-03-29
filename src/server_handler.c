#include "csapp.h"
#include "server_handler.h"
#include "global.h"
#include <sys/stat.h>
#include <fcntl.h>

void handle_get(int connfd, char *filename, int offset)
{
    response_t resp;
    memset(&resp, 0, sizeof(response_t));

    // just for security
    // since i dont want the client to get access to non authorised files
    // now it will just send files that are present in the working directory
    // of the server (now its results/server but i will try to make it more dynamic later)
    // so i just check if he is truing to change the directory and rejects the request direaclty
    // AS I SAID THIS IS ONLY FOR NOW I WILL CHANGE IT LATER :D
    if (strchr(filename, '/') != NULL || strchr(filename, '\\') != NULL || strstr(filename, "..") != NULL)
    {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = (int)htonl(0);
        strncpy(resp.message, "Invalid filename: directories not allowed", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(response_t));
        return;
    }

    system("mkdir -p results/server");

    char filepath[512];
    snprintf(filepath, sizeof(filepath), "results/server/%s", filename);

    int fd = open(filepath, O_RDONLY);
    if (fd < 0)
    {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = (int)htonl(0);
        strncpy(resp.message, "File not found or access denied", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(response_t));
        return;
    }

    struct stat sbuf;
    if (fstat(fd, &sbuf) < 0)
    {
        close(fd);
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = (int)htonl(0);
        strncpy(resp.message, "Server error during stat", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(response_t));
        return;
    }

    if (offset < 0 || offset > sbuf.st_size)
    {
        close(fd);
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = (int)htonl(0);
        strncpy(resp.message, "Invalid resume offset", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(response_t));
        return;
    }

    if (offset > 0)
    {
        if (lseek(fd, offset, SEEK_SET) == (off_t)-1)
        {
            close(fd);
            resp.status = (status_t)htonl((uint32_t)ERROR);
            resp.size = (int)htonl(0);
            strncpy(resp.message, "Server error: could not resume file offset", MAX_NAME_LEN - 1);
            Rio_writen(connfd, &resp, sizeof(response_t));
            return;
        }
    }

    int remaining = sbuf.st_size - offset;
    if (remaining < 0)
        remaining = 0;

    resp.status = (status_t)htonl((uint32_t)OK);
    resp.size = (int)htonl((uint32_t)remaining);
    strncpy(resp.message, "OK", MAX_NAME_LEN - 1);

    // response
    Rio_writen(connfd, &resp, sizeof(response_t));

    // stream
    char buf[MAXLINE];
    ssize_t n;
    while ((n = read(fd, buf, MAXLINE)) > 0)
    {
        Rio_writen(connfd, buf, n);
    }
    close(fd);
}

void handle_client(int connfd)
{
    request_t req;

    while (1)
    {
        if (Rio_readn(connfd, &req, sizeof(request_t)) <= 0)
        {
            // printf("Client disconnected\n");
            break;
        }

        typereq_t type = (typereq_t)ntohl((uint32_t)req.type);
        int offset = (int)ntohl((uint32_t)req.offset);
        char *filename = req.filename;

        if (type == QUIT)
        {
            break;
        }

        switch (type)
        {
        case GET:
            handle_get(connfd, filename, offset);
            break;
        default:
        {
            response_t resp;
            memset(&resp, 0, sizeof(response_t));
            resp.status = (status_t)htonl((uint32_t)ERROR);
            resp.size = (int)htonl(0);
            strncpy(resp.message, "Command not supported by server", MAX_NAME_LEN - 1);
            Rio_writen(connfd, &resp, sizeof(response_t));
            break;
        }
        }
    }
}