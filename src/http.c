#include "http.h"
#include "net.h"
#include "reactor.h"
#include <string.h>
#include <stdio.h>

const char* HTTP_METHODS[] = {"GET", "POST", "PUT", "PATCH", "DELETE"};
/*
- Strip leading '/' chars.
- If the result is empty → replace with "index.html" (the / case).
- If it ends with '/' → append "index.html" (the /sub/ case).
- Otherwise leave as-is (e.g. /sub/file.html → sub/file.html).
*/
static int normalize_request_path(char *path) {
    if (path == NULL) return -1;
    char *p = path;
    while (*p == '/') p++;
    if (*p == '\0') {
        strcpy(path, "index.html");
        return 0;
    }
    char *seg_start = p;
    for (char *q = p;; q++) {
        if (*q == '/' || *q == '\0') {
            size_t seg_len = (size_t)(q - seg_start);
            if (seg_len == 2 && memcmp(seg_start, "..", 2) == 0) return -1;
            if (seg_len == 1 && seg_start[0] == '.') return -1;
            if (*q == '\0') break;
            seg_start = q + 1;
        }
    }
    size_t len = strlen(p);
    memmove(path, p, len);
    path[len] = '\0';
    if (len > 0 && path[len - 1] == '/')
        strcpy(path + len, "index.html");
    return 0;
}
int extract_http_line(const char* message, char method[REQUEST_MESSAGE], char path[REQUEST_PATH], char protocol[REQUEST_PROTOCOL]) { 
    char bufMethod[16];
    char bufPath[256];
    char bufProtocol[16];
    if(sscanf(message, "%15s %255s %15s", bufMethod, bufPath, bufProtocol) < 3) {
        return -1;
    }

    snprintf(method, REQUEST_MESSAGE, "%s", bufMethod);
    snprintf(path, REQUEST_PATH, "%s", bufPath);
    snprintf(protocol, REQUEST_PROTOCOL, "%s", bufProtocol);
    return 1;
}
int validate_request_method(char* request_method) {
    size_t n = sizeof(HTTP_METHODS)/sizeof(HTTP_METHODS[0]);
    for(size_t i = 0; i < n; i++) {
        if(strcmp(request_method, HTTP_METHODS[i]) == 0)
            return 1;
    }
    return -1;
}
void http_build_response(http_conn_t *conn, char* status, char* body)
{
    int n = snprintf(conn->response, sizeof(conn->response),
        "HTTP/1.1 %s\r\n"
        "Content-Type: text/plain; charset=utf-8\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s", status, strlen(body), body);
    conn->response_len = (size_t)n;
    conn->response_sent = 0;
}
void http_on_read(worker_ctx_t* worker, handler_t* item){
    http_conn_t* conn = (http_conn_t*) item->app_data;
    ssize_t count = read(item->fd, conn->read_buf + conn ->read_len, sizeof(conn->read_buf) -1 - conn->read_len);

    if(count == -1){
        if(errno == EAGAIN || errno == EWOULDBLOCK)
            return; // check EAGAIN EWOULDBLOCK
        reactor_remove(worker, item);
        return;
    }
    if(count == 0){
        reactor_remove(worker, item); //dlaczego klient zamknal
        return;
    }
    conn ->read_len += count;
    conn-> read_buf[conn->read_len] = '\0';
    // protocol says that the whole request ends with such str
    if(strstr(conn->read_buf, "\r\n\r\n") == NULL) return;
    printf("%s line\n", conn->read_buf);    
    if (extract_http_line(conn->read_buf, conn->method, conn->path, conn->protocol) < 0) {
        http_build_response(conn, "400 Bad Request", "");
        reactor_modify(worker->epoll_fd, item, EPOLLOUT);
        printf("Response! \n");
        return;
    }
    if (validate_request_method(conn->method) < 0) {
        http_build_response(conn, "405 Method Not Allowed", "");
        reactor_modify(worker->epoll_fd, item, EPOLLOUT);
        printf("Response! \n");
        return;
    }
    char absolute_request_path[REQUEST_PATH] = "";
    char buffor[MAX_BUFFOR_SIZE];
    if (join_paths(absolute_request_path, g_server_path) < 0) {
        http_build_response(conn, "500 Internal Server Error", "");
        reactor_modify(worker->epoll_fd, item, EPOLLOUT);
        printf("Response! \n");
        return;
    }
    if (normalize_request_path(conn->path) < 0) {
        http_build_response(conn, "403 Forbidden", "");
        reactor_modify(worker->epoll_fd, item, EPOLLOUT);
        return;
    }   

    if (join_paths(absolute_request_path, conn->path) < 0) {
        http_build_response(conn, "500 Internal Server Error", "");
        reactor_modify(worker->epoll_fd, item, EPOLLOUT);
        printf("Response! \n");
        return;
    }

    if (get_file_content(absolute_request_path, buffor) < 0)
        http_build_response(conn, "404 Not Found", "");
    else
    {
        http_build_response(conn, "200 OK", buffor);
        printf("Response! \n");
    }

    reactor_modify(worker->epoll_fd, item, EPOLLOUT);  // oddaj pętlę

}
void http_on_write(worker_ctx_t *worker, handler_t *item) {
    http_conn_t *conn = (http_conn_t *)item->app_data;
    size_t remaining = conn->response_len - conn->response_sent;

    ssize_t written = write(item->fd, conn->response + conn->response_sent, remaining);
    if (written < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) return;
        reactor_remove(worker, item);
        return;
    }
    conn->response_sent += written;

    if (conn->response_sent == conn->response_len)
        reactor_remove(worker, item);   // Connection: close → koniec, zamykamy
}