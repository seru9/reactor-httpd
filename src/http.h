#ifndef HTTP_H
#define HTTP_H

#include "net.h"
#include <stddef.h>

#define REQUEST_MESSAGE 16
#define REQUEST_PATH 1024
#define REQUEST_PROTOCOL 16
#define NUMBER_OF_METHODS 5

extern const char* HTTP_METHODS[];
extern char g_server_path[MAX_PATH_LEN];
struct HTTP_Header {
    char* key;
    char* value;
};
typedef struct{
    int fd;
    char read_buf[MAX_MESSAGE_SIZE];
    size_t read_len;
    char method[REQUEST_MESSAGE];
    char path[REQUEST_PATH];
    char protocol[REQUEST_PROTOCOL];
    char response[MAX_BUFFOR_SIZE];
    size_t response_len;
    size_t response_sent;
}http_conn_t;
void http_on_read(worker_ctx_t *worker, handler_t *item);
void http_on_write(worker_ctx_t *worker, handler_t *item);

void http_build_response(http_conn_t *conn, char* status, char* body);

int extract_http_line(const char* message, char method[REQUEST_MESSAGE], char path[REQUEST_PATH], char protocol[REQUEST_PROTOCOL]);

int validate_request_method(char* request_method);

#endif // HTTP_H