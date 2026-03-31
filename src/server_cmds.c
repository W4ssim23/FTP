#include "csapp.h"
#include "server_cmds.h"
#include "global.h"
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/file.h>

static int receive_req(int connfd, request_t *req)
{
    if (rio_readn(connfd, req, sizeof(request_t)) <= 0)
    {
        return -1;
    }
    req->type = (typereq_t)ntohl((uint32_t)req->type);
    req->offset = (int)ntohl((uint32_t)req->offset);
    return 0;
}

static void send_resp(int connfd, status_t status, int size, char *message)
{
    response_t resp;
    memset(&resp, 0, sizeof(response_t));
    resp.status = (status_t)htonl((uint32_t)status);
    resp.size = (int)htonl((uint32_t)size);
    strncpy(resp.message, message, MAX_NAME_LEN - 1);
    Rio_writen(connfd, &resp, sizeof(response_t));
}

void handle_client(int connfd)
{
    request_t req;

    while (1)
    {
        if (receive_req(connfd, &req) < 0)
        {
            fprintf(stderr, "\033[35mClient disconnected, \033[31mworker %d\033[35m is free\033[0m\n", getpid());
            break;
        }

        if (req.type == QUIT)
        {
            fprintf(stderr, "\033[35mClient left, \033[31mworker %d\033[35m is free\033[0m\n", getpid());
            break;
        }

        switch (req.type)
        {
        case GET:
            handle_get(connfd, req.filename, req.offset);
            break;
        case LS:
            handle_ls(connfd);
            break;
        case RM:
            handle_rm(connfd, req.filename);
            break;
        case PUT:
            handle_put(connfd, req.filename, req.offset);
            break;
        default:
            send_resp(connfd, ERROR, 0, "Command not supported by server");
            break;
        }
    }
}

void handle_get(int connfd, char *filename, int offset)
{
    if (strstr(filename, "..") != NULL || filename[0] == '/')
    {
        send_resp(connfd, ERROR, 0, "Invalid filename: directories not allowed");
        return;
    }

    system("mkdir -p results/server");

    char filepath[512];
    snprintf(filepath, sizeof(filepath), "results/server/%s", filename);

    int fd = open(filepath, O_RDONLY);
    if (fd < 0)
    {
        send_resp(connfd, ERROR, 0, "File not found or access denied");
        return;
    }

    if (flock(fd, LOCK_SH) < 0)
    {
        close(fd);
        send_resp(connfd, ERROR, 0, "File lock error");
        return;
    }

    struct stat sbuf;
    if (fstat(fd, &sbuf) < 0)
    {
        close(fd);
        send_resp(connfd, ERROR, 0, "Server error during stat");
        return;
    }

    if (offset < 0 || offset > sbuf.st_size)
    {
        close(fd);
        send_resp(connfd, ERROR, 0, "Invalid resume offset");
        return;
    }

    if (offset > 0)
    {
        if (lseek(fd, offset, SEEK_SET) == (off_t)-1)
        {
            close(fd);
            send_resp(connfd, ERROR, 0, "Server error: could not resume file offset");
            return;
        }
    }

    int remaining = sbuf.st_size - offset;
    if (remaining < 0)
        remaining = 0;

    send_resp(connfd, OK, remaining, "OK");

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
    system("mkdir -p results/server");

    int pipefd[2];
    if (pipe(pipefd) < 0)
    {
        send_resp(connfd, ERROR, 0, "pipe failed");
        return;
    }

    pid_t pid = fork();
    if (pid < 0)
    {
        close(pipefd[0]);
        close(pipefd[1]);
        send_resp(connfd, ERROR, 0, "fork failed");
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
        send_resp(connfd, ERROR, 0, "malloc failed");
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
                send_resp(connfd, ERROR, 0, "realloc failed");
                return;
            }
            listing = tmp;
        }

        memcpy(listing + total, buf, n);
        total += n;
    }

    close(pipefd[0]);
    waitpid(pid, NULL, 0);

    send_resp(connfd, OK, (int)total, "OK");

    if (total > 0)
        Rio_writen(connfd, listing, total);

    free(listing);
}

void handle_rm(int connfd, char *path)
{
    if (path == NULL || path[0] == '\0')
    {
        send_resp(connfd, ERROR, 0, "Usage: rm <path>");
        return;
    }

    if (strstr(path, "..") != NULL || path[0] == '/')
    {
        send_resp(connfd, ERROR, 0, "Invalid path");
        return;
    }

    system("mkdir -p results/server");

    char fullpath[MAX_PATH_LEN];
    snprintf(fullpath, sizeof(fullpath), "results/server/%s", path);

    struct stat st;
    if (stat(fullpath, &st) < 0)
    {
        send_resp(connfd, ERROR, 0, "Not found");
        return;
    }

    int fd = open(fullpath, O_RDONLY);
    if (fd < 0)
    {
        send_resp(connfd, ERROR, 0, "Not found or access denied");
        return;
    }

    if (flock(fd, LOCK_EX) < 0)
    {
        close(fd);
        send_resp(connfd, ERROR, 0, "File lock error");
        return;
    }

    if (unlink(fullpath) < 0)
    {
        close(fd);
        send_resp(connfd, ERROR, 0, "Remove failed");
        return;
    }

    close(fd);
    send_resp(connfd, OK, 0, "Removed successfully");
}

void handle_put(int connfd, char *filename, int filesize)
{
    if (filename == NULL || filename[0] == '\0')
    {
        send_resp(connfd, ERROR, 0, "Usage: put <filename>");
        return;
    }

    if (strchr(filename, '/') != NULL || strchr(filename, '\\') != NULL || strstr(filename, "..") != NULL)
    {
        send_resp(connfd, ERROR, 0, "Not allowed");
        return;
    }

    if (filesize < 0)
    {
        send_resp(connfd, ERROR, 0, "Invalid file size");
        return;
    }

    system("mkdir -p results/server");

    char filepath[MAX_PATH_LEN];
    snprintf(filepath, sizeof(filepath), "results/server/%s", filename);

    int fd = open(filepath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
    {
        send_resp(connfd, ERROR, 0, "Couldnt creat file");
        return;
    }

    if (flock(fd, LOCK_EX) < 0)
    {
        close(fd);
        send_resp(connfd, ERROR, 0, "File lock error");
        return;
    }

    send_resp(connfd, OK, filesize, "Ready to receive file");

    char buf[MAXLINE];
    int remaining = filesize;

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