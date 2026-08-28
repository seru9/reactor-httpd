#ifndef NET_H
#define NET_H

#define _GNU_SOURCE
#include <sys/types.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <signal.h>
#include <string.h>

#define BACKLOG_SIZE 4
#define MAX_BUFFOR_SIZE 4096 
#define MAX_MESSAGE_SIZE 1024 
#define MAX_PATH_LEN 1024
#define MAX_FILE_NAME 256 
#define MAX_CLIENTS 10000
#define NUM_CORES_GLOBAL 16
#define MAX_FDS 65536

#define ERR(source) (perror(source), fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), exit(EXIT_FAILURE))
//structs 
typedef struct worker_ctx worker_ctx_t;
typedef struct handler handler_t;
typedef void (*event_cb)(worker_ctx_t *worker, handler_t *item);

struct worker_ctx {
    int id;
    int epoll_fd;
    pthread_t thread_id;
};
struct handler { // Ha
    int fd;
    event_cb on_read;
    event_cb on_write;
    void *app_data;
}; 
// File System & Path Helpers
bool path_exists(const char *path);
bool is_directory(const char *path);
bool is_regular_file(const char *path);
void resolve_absolute_path(const char *input_path, char *output_buffer);
int check_path(char* path);
int does_dir_contain(char path[MAX_PATH_LEN], char file[MAX_FILE_NAME]);
void createDir(const char *path);
int join_paths(char* path1, char* path2);
int get_file_content(char* file_path, char buffor[MAX_BUFFOR_SIZE]);

// Signal & Network Functions
int sethandler(void (*f)(int), int sigNo);
int make_tcp_socket(void);
int bind_tcp_socket(uint16_t port, int backlog_size);
int add_new_client(int sfd);
ssize_t bulk_read(int fd, char *buf, size_t count);
ssize_t bulk_write(int fd, char *buf, size_t count);
size_t read_by_1_byte(int client_fd, char *readBuf);
int make_socket_non_blocking(int sfd);

#endif 