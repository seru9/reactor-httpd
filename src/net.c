#include "net.h"
#include <asm-generic/socket.h>
#include <netinet/in.h>


#ifndef TEMP_FAILURE_RETRY
#define TEMP_FAILURE_RETRY(expression)             \
    (__extension__({                               \
        long int __result;                         \
        do                                         \
            __result = (long int)(expression);     \
        while (__result == -1L && errno == EINTR); \
        __result;                                  \
    }))
#endif

bool path_exists(const char *path) {
    struct stat buffer;
    return (stat(path, &buffer) == 0);
}

bool is_directory(const char *path) {
    struct stat buffer;
    if (stat(path, &buffer) != 0) return false;
    return S_ISDIR(buffer.st_mode);
}

bool is_regular_file(const char *path) {
    struct stat buffer;
    if (stat(path, &buffer) != 0) return false;
    return S_ISREG(buffer.st_mode);
}

int sethandler(void (*f)(int), int sigNo) {
    struct sigaction act;
    memset(&act, 0, sizeof(struct sigaction));
    act.sa_handler = f;
    if (-1 == sigaction(sigNo, &act, NULL))
        return -1;
    return 0;
}

int make_tcp_socket(void) {
    int sock = socket(PF_INET, SOCK_STREAM, 0);
    if (sock < 0) ERR("socket");
    return sock;
}

int bind_tcp_socket(uint16_t port, int backlog_size) {
    struct sockaddr_in addr;
    int socketfd, t = 1;
    socketfd = make_tcp_socket();
    memset(&addr, 0, sizeof(struct sockaddr_in));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY); 
    if (setsockopt(socketfd, SOL_SOCKET, SO_REUSEADDR, &t, sizeof(t)))
        ERR("setsockopt");
    if (bind(socketfd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
        ERR("bind");
    if (listen(socketfd, backlog_size) < 0)
        ERR("listen");
    return socketfd;
}
int bind_tcp_socket_modern(uint16_t port, int backlog_size) {
    struct sockaddr_in addr;
    int socketfd, t = 1;
    socketfd = make_tcp_socket();
    memset(&addr, 0, sizeof(struct sockaddr_in));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY); 
    if (setsockopt(socketfd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &t, sizeof(t)))
        ERR("setsockopt");
    if (bind(socketfd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
        ERR("bind");
    if (listen(socketfd, backlog_size) < 0)
        ERR("listen");
    return socketfd;
}
int add_new_client(int sfd) {
    int nfd;
    if ((nfd = TEMP_FAILURE_RETRY(accept(sfd, NULL, NULL))) < 0) {
        if (EAGAIN == errno || EWOULDBLOCK == errno)
            return -1;
        ERR("accept");
    }
    return nfd;
}

ssize_t bulk_write(int fd, char *buf, size_t count) {
    int c;
    size_t len = 0;
    do {
        c = TEMP_FAILURE_RETRY(write(fd, buf, count));
        if (c < 0) return c;
        buf += c;
        len += c;
        count -= c;
    } while (count > 0);
    return len;
}

size_t read_by_1_byte(int client_fd, char *readBuf) {
    size_t total_read = 0;
    while (total_read < MAX_MESSAGE_SIZE - 1) {
        char c;
        ssize_t n = read(client_fd, &c, 1);
        if (n == 0 || (n < 0 && errno != EINTR)) return -1;
        readBuf[total_read++] = c;
        if (c == '\n') break;
    }
    readBuf[total_read] = '\0';
    return total_read;
}


void resolve_absolute_path(const char *input_path, char *output_buffer) {
    char temp_path[MAX_PATH_LEN];
    if (realpath(input_path, temp_path) != NULL) {
        strncpy(output_buffer, temp_path, MAX_PATH_LEN);
    } else {
        if (input_path[0] == '/') {
            strncpy(output_buffer, input_path, MAX_PATH_LEN);
        } else {
            if (getcwd(temp_path, sizeof(temp_path)) != NULL) {
                int written = snprintf(output_buffer, MAX_PATH_LEN, "%s/%s", temp_path, input_path);
                if (written >= MAX_PATH_LEN || written < 0) {
                    ERR("snprintf - paths too long");
                    return;
                }
            } else {
                strncpy(output_buffer, input_path, MAX_PATH_LEN);
            }
        }
    }
    output_buffer[MAX_PATH_LEN - 1] = '\0';
}

int does_dir_contain(char path[MAX_PATH_LEN], char file[MAX_FILE_NAME]) {
    if (!path || !file) return 0;
    DIR *dir = opendir(path);
    if (!dir) return -1;
        
    struct dirent *entry;
    int does_contain = 0; 
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        if (strcmp(entry->d_name, file) == 0) {
            does_contain = 1;
            break;
        }
    }
    closedir(dir); 
    return does_contain;
}

int join_paths(char* path1, char* path2) {
    if (!path1 || !path2) return 0;
    size_t len1 = strlen(path1);
    if (len1 == 0) {
        int written = snprintf(path1, MAX_PATH_LEN, "%s", path2);
        if (written < 0 || (size_t)written >= MAX_PATH_LEN) return -1;
        return 1;
    }
    while (*path2 == '/') path2++;
    
    int need_slash = (path1[len1 - 1] != '/');
    int written = need_slash 
        ? snprintf(path1 + len1, MAX_PATH_LEN - len1, "/%s", path2)
        : snprintf(path1 + len1, MAX_PATH_LEN - len1, "%s", path2);

    if (written < 0 || (size_t)written >= (MAX_PATH_LEN - len1)) return -1;
    return 1;
}

int get_file_content(char* file_path, char buffor[MAX_BUFFOR_SIZE]) {
    if (!file_path || !buffor) return 0;
    FILE* file = fopen(file_path, "r");
    if (!file) return -1;
    
    char temp_buffor[MAX_BUFFOR_SIZE];
    size_t bytes_read = fread(temp_buffor, 1, sizeof(temp_buffor) - 1, file);
    temp_buffor[bytes_read] = '\0'; 
    snprintf(buffor, MAX_BUFFOR_SIZE, "%s", temp_buffor); 
    fclose(file);
    return 1;
}
int make_socket_non_blocking(int sfd) {
    int flags = fcntl(sfd, F_GETFL, 0);
    if (flags == -1) return -1;
    flags |= O_NONBLOCK;
    if (fcntl(sfd, F_SETFL, flags) == -1) return -1;
    return 0;
}
