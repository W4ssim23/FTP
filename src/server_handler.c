#include "csapp.h"
#include "server_handler.h"
#include "global.h"
#include <sys/stat.h>
#include <fcntl.h>

// add receive request send responce to fix repetitive code

void handle_client(int connfd)
{
    request_t req;

    while (1)
    {
        if (rio_readn(connfd, &req, sizeof(request_t)) <= 0)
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
        case LS:
            handle_ls(connfd);
            break;
        case RM:
            handle_rm(connfd, filename);
            break;
        case PUT:
            handle_put(connfd, filename, offset);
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

extern char **environ;

void handle_ls(int connfd)
{
    response_t resp;
    memset(&resp, 0, sizeof(response_t));

    system("mkdir -p results/server");

    int pipefd[2];
    if (pipe(pipefd) < 0)
    {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "pipe failed", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(resp));
        return;
    }

    pid_t pid = fork();
    if (pid < 0)
    {
        close(pipefd[0]);
        close(pipefd[1]);

        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "fork failed", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(resp));
        return;
    }

    if (pid == 0)
    {
        close(pipefd[0]);

        if (dup2(pipefd[1], 1) < 0)
            exit(1);

        if (dup2(pipefd[1], 2) < 0)
            exit(1);

        close(pipefd[1]);

        char *argv[] = {"ls", "./results/server", NULL};
        execve("/bin/ls", argv, environ);

        exit(1);
    }

    close(pipefd[1]);

    size_t capacity = 4096;
    size_t total = 0;
    char *listing = malloc(capacity);
    if (listing == NULL)
    {
        close(pipefd[0]);
        waitpid(pid, NULL, 0);

        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "malloc failed", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(resp));
        return;
    }

    char buf[MAXLINE];
    ssize_t n;

    while ((n = read(pipefd[0], buf, sizeof(buf))) > 0)
    {
        if (total + n > capacity)
        {
            while (total + n > capacity)
                capacity *= 2;

            char *tmp = realloc(listing, capacity);
            if (tmp == NULL)
            {
                free(listing);
                close(pipefd[0]);
                waitpid(pid, NULL, 0);

                resp.status = (status_t)htonl((uint32_t)ERROR);
                resp.size = htonl(0);
                strncpy(resp.message, "realloc() failed", MAX_NAME_LEN - 1);
                Rio_writen(connfd, &resp, sizeof(resp));
                return;
            }
            listing = tmp;
        }

        memcpy(listing + total, buf, n);
        total += n;
    }

    close(pipefd[0]);
    waitpid(pid, NULL, 0);

    resp.status = (status_t)htonl((uint32_t)OK);
    resp.size = (int)htonl((uint32_t)total);
    strncpy(resp.message, "OK", MAX_NAME_LEN - 1);

    Rio_writen(connfd, &resp, sizeof(resp));

    if (total > 0)
        Rio_writen(connfd, listing, total);

    free(listing);
}

void handle_rm(int connfd, char *path)
{
    response_t resp;
    memset(&resp, 0, sizeof(response_t));

    if (path == NULL || path[0] == '\0')
    {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "Usage: rm <path>", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(resp));
        return;
    }

    if (strstr(path, "..") != NULL || path[0] == '/')
    {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "Invalid path", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(resp));
        return;
    }

    system("mkdir -p results/server");

    char fullpath[MAX_PATH_LEN];
    snprintf(fullpath, sizeof(fullpath), "results/server/%s", path);

    struct stat st;
    if (stat(fullpath, &st) < 0)
    {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "Not found", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(resp));
        return;
    }

    int rc;
    if (S_ISDIR(st.st_mode))
        rc = rmdir(fullpath);
    else
        rc = unlink(fullpath);

    if (rc < 0)
    {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "Remove failed", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(resp));
        return;
    }

    resp.status = (status_t)htonl((uint32_t)OK);
    resp.size = htonl(0);
    strncpy(resp.message, "Removed successfully", MAX_NAME_LEN - 1);
    Rio_writen(connfd, &resp, sizeof(resp));
}

void handle_put(int connfd, char *filename, int filesize)
{
    response_t resp;
    memset(&resp, 0, sizeof(response_t));

    if (filename == NULL || filename[0] == '\0')
    {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "Usage: put <filename>", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(resp));
        return;
    }

    if (strchr(filename, '/') != NULL || strchr(filename, '\\') != NULL || strstr(filename, "..") != NULL)
    {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "Not allowed", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(resp));
        return;
    }

    if (filesize < 0)
    {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "Invalid file size", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(resp));
        return;
    }

    system("mkdir -p results/server");

    char filepath[MAX_PATH_LEN];
    snprintf(filepath, sizeof(filepath), "results/server/%s", filename);

    int fd = open(filepath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
    {
        resp.status = (status_t)htonl((uint32_t)ERROR);
        resp.size = htonl(0);
        strncpy(resp.message, "Couldnt creat file", MAX_NAME_LEN - 1);
        Rio_writen(connfd, &resp, sizeof(resp));
        return;
    }

    // ack
    resp.status = (status_t)htonl((uint32_t)OK);
    resp.size = (int)htonl((uint32_t)filesize);
    strncpy(resp.message, "Ready to receive file", MAX_NAME_LEN - 1);
    Rio_writen(connfd, &resp, sizeof(resp));

    char buf[MAXLINE];
    int remaining = filesize;

    // we either get the full file , or delete the part we got so far (in case of an error)
    while (remaining > 0)
    {
        int to_read = remaining > MAXLINE ? MAXLINE : remaining;
        ssize_t n = rio_readn(connfd, buf, to_read);

        if (n <= 0)
        {
            close(fd);
            unlink(filepath);
            return;
        }

        if (write(fd, buf, n) != n)
        {
            close(fd);
            unlink(filepath);
            return;
        }

        remaining -= n;
    }

    close(fd);
}
