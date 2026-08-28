#include "reactor.h"

extern volatile sig_atomic_t last_signal;
void reactor_run(int epoll_fd, worker_ctx_t *worker_context) {
    struct epoll_event events[MAX_CLIENTS];

    while (last_signal != SIGINT) {
        int nfds = epoll_wait(epoll_fd, events, MAX_CLIENTS, -1);

        for (int i = 0; i < nfds; i++) {
            // Obtain handler pointer (may point to any handler type)
            handler_t *item = (handler_t *)events[i].data.ptr;
            
            if (events[i].events & (EPOLLERR | EPOLLHUP)) {
                reactor_remove(worker_context, item);
                continue;
            }
            // Polymorphic callback invocation
            if(events[i].events & EPOLLIN && !item){

            }
            if (events[i].events & EPOLLIN && item->on_read) {
                printf("<%d> ON_READ\n", getpid());
                item->on_read(worker_context, item);
            }
            else if (events[i].events & EPOLLOUT && item->on_write) {
                printf("<%d>  ON_WRITE\n", getpid());
                item->on_write(worker_context, item);
            }
        }
    }
}
// alternative for my handle_new_connection
void reactor_register(int epoll_fd, handler_t *item, uint32_t events) { //events = EPOLLIN / EPOLLOUT
    struct epoll_event ev;
    ev.events = events;
    ev.data.ptr = item; //like opaque metadata to connect epoll_fd and handler_t both ways       
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, item->fd, &ev) < 0)
        ERR("epoll_ctl ADD");
}
void reactor_modify(int epoll_fd, handler_t *item, uint32_t events){
    struct epoll_event ev;
    ev.events = events;
    ev.data.ptr = item;
    if(epoll_ctl(epoll_fd, EPOLL_CTL_MOD, item->fd, &ev) < 0)
        ERR("epoll_ctl MOD");
}
void reactor_remove(worker_ctx_t *worker, handler_t *item) {
    epoll_ctl(worker->epoll_fd, EPOLL_CTL_DEL, item->fd, NULL);
    close(item->fd);
    item->on_read = NULL;
    item->on_write = NULL;
    item->app_data = NULL;
}