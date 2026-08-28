#include "net.h"
#include "http.h"
#include "reactor.h"
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/epoll.h>
#include <netinet/in.h>

volatile sig_atomic_t last_signal; //used in reactor.c
worker_ctx_t* workers;
handler_t reactor_registry[MAX_FDS];
http_conn_t http_connections[MAX_FDS]; // not sure best way 65kb is much
char g_server_path[MAX_PATH_LEN];
int g_tcp_port;
void SIGINT_handler(int sigNo) {
    last_signal = sigNo;
}

void* worker_thread(void* arg) {
    worker_ctx_t *worker = (worker_ctx_t*)arg;
    printf("Worker %d starting dispatches events (epoll_fd=%d)\n", worker->id, worker->epoll_fd);
    reactor_run(worker->epoll_fd, worker);
    return NULL;
}

void accept_handler(worker_ctx_t *worker, handler_t *listener_item) {
    static int rr_counter = 0;

    while (last_signal != SIGINT) {
        int client_fd = accept(listener_item->fd, NULL, NULL);
        if (client_fd == -1) break;               // EAGAIN → koniec partii
        if (client_fd >= MAX_FDS) { close(client_fd); continue; }

        make_socket_non_blocking(client_fd);

        http_conn_t *conn = &http_connections[client_fd];
        memset(conn, 0, sizeof(*conn));
        conn->fd = client_fd;

        handler_t *item = &reactor_registry[client_fd];
        item->fd = client_fd;
        item->on_read = http_on_read;
        item->on_write = http_on_write;
        item->app_data = conn;

        int target = rr_counter % NUM_CORES_GLOBAL;
        rr_counter++;
        reactor_register(workers[target].epoll_fd, item, EPOLLIN);
    }
}

void server() {
    int listener = bind_tcp_socket(g_tcp_port, BACKLOG_SIZE);
    make_socket_non_blocking(listener);
    int acceptor_epoll = epoll_create1(0);

    handler_t *listener_item = &reactor_registry[listener];
    listener_item->fd = listener;
    listener_item->on_read = accept_handler;
    listener_item->on_write = NULL;
    listener_item->app_data = NULL;
    reactor_register(acceptor_epoll, listener_item, EPOLLIN);

    workers = calloc(NUM_CORES_GLOBAL, sizeof(worker_ctx_t));
    for (int i = 0; i < NUM_CORES_GLOBAL; i++) {
        workers[i].id = i;
        workers[i].epoll_fd = epoll_create1(0);
        pthread_create(&workers[i].thread_id, NULL, worker_thread, &workers[i]);
    }
    
    printf("HTTP epoll reactor (%d workers) on 0.0.0.0:%d, root=%s\n",
           NUM_CORES_GLOBAL, g_tcp_port, g_server_path);
    reactor_run(acceptor_epoll, NULL);   // nigdy nie wraca
}

int main(int argc, char** argv) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <port> <server_path>\n", argv[0]);
        return 1;
    }
    sethandler(SIGINT_handler, SIGINT);
    sethandler(SIG_IGN, SIGPIPE);

    g_tcp_port = atoi(argv[1]);
    snprintf(g_server_path, MAX_PATH_LEN, "%s", argv[2]);

    resolve_absolute_path(g_server_path, g_server_path);
    if (!path_exists(g_server_path) || !is_directory(g_server_path)) {
        fprintf(stderr, "Path <%s>: invalid\n", g_server_path);
        return 1;
    }

    server();
    return 0;
}
