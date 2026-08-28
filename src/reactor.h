#ifndef REACTOR_H
#define REACTOR_H
#include "net.h"

void reactor_run(int epoll_fd, worker_ctx_t *worker_context);
void reactor_register(int epoll_fd, handler_t *item, uint32_t events);
void reactor_remove(worker_ctx_t *worker, handler_t *item);
void reactor_modify(int epoll_fd, handler_t *item, uint32_t events);
#endif