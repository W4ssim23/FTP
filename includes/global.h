#ifndef CONFIG_H
#define CONFIG_H

#ifndef MAX_CLIENTS
#define MAX_CLIENTS 10
#endif

#ifndef MAX_SERVERS
#define MAX_SERVERS 10
#endif

#define MAX_NAME_LEN 256
#define MAX_PATH_LEN 512

#ifndef LB_PORT
#define LB_PORT 2121
#endif

#ifndef SRV_PORT
#define SRV_PORT 38400
#endif

typedef enum
{
    GET = 1,
    PUT = 2,
    LS = 3,
    CD = 4,
    PWD = 5,
    QUIT = 6,
    RECONNECT = 7,
    MKDIR = 8,
    RM = 9
} typereq_t;

typedef enum
{
    OK = 200,
    ERROR = 501
} status_t;

typedef enum
{
    STAND_ALONE = 0,
    LOAD_BALANCER = 1,
} cnx_t;

typedef struct
{
    cnx_t mode;
    int port;
} reconnect_resp_t;

typedef struct
{
    char *host;
    int lb_port;
    int port;
    char username[MAX_NAME_LEN];
    char password[MAX_NAME_LEN];
} conn_ctx_t;

typedef struct request_t
{
    typereq_t type;
    int offset; // i think i have to change the name to : value , more generic
    char filename[MAX_NAME_LEN];
} request_t;

typedef struct response_t
{
    status_t status;
    int size;
    char message[MAX_NAME_LEN];
} response_t;

typedef struct
{
    char username[MAX_NAME_LEN];
    char password[MAX_NAME_LEN];
} auth_req_t;

typedef struct
{
    status_t status;
    char message[MAX_NAME_LEN];
} auth_resp_t;

#endif