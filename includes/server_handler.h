#ifndef SERVER_HANDLER_H
#define SERVER_HANDLER_H

void handle_client(int connfd);
void handle_ls(int connfd);
void handle_rm(int connfd, char *path);
void handle_mkdir(int connfd, char *path);
void handle_cd(int connfd, char *path);
void handle_pwd(int connfd);
void handle_get(int connfd, char *filename, int offset);


#endif