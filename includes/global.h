#ifndef CONFIG_H
#define CONFIG_H

#ifndef MAX_CLIENTS
#define MAX_CLIENTS 10
#endif


#define MAX_NAME_LEN 256
//might store some default settings and macros here is they are not defined idk 

typedef enum {
    GET = 1,
    PUT = 2,
    LS = 3,
    CD = 4,
    PWD = 5,
    QUIT = 6
} typereq_t;

typedef enum {
    OK = 200,
    ERROR = 501
} status_t;


typedef struct request_t {
    typereq_t type;
    int offset;
    char filename[MAX_NAME_LEN];
} request_t;

typedef struct response_t {
    status_t status;
    int size;
    char message[MAX_NAME_LEN];
} response_t;

#endif