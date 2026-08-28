# How new clients and requests flow through this epoll reactor

## 1. Server startup

```mermaid
sequenceDiagram
    participant Main as main
    participant Listener as Listening socket
    participant AcceptLoop as Accept loop (epoll)
    participant Workers as 16 workers (threads)

    Main->>Listener: bind_tcp_socket() → listening socket (non-blocking)
    Main->>AcceptLoop: reactor_register(listener, on_read=accept_handler)<br/>→ "tell me when a new client arrives"
    Main->>Workers: start 16 threads, each with its own epoll
    Workers->>Workers: reactor_run(worker->epoll_fd) → own event loop
    Main->>AcceptLoop: main thread runs reactor_run(acceptor_epoll)<br/>→ never returns
```

## 2. Event loop — the dispatcher (`reactor_run`)

```mermaid
flowchart TD
    A["epoll_wait() — wait for an event on any watched socket"] --> B{"Is the socket failing?<br/>(EPOLLERR / EPOLLHUP)"}
    B -->|yes| R["reactor_remove()<br/>remove from epoll, close socket, forget it"]
    B -->|no| C{"Can we read? (EPOLLIN)"}
    C -->|yes| E["Run read handler (item->on_read):<br/>accept_handler → accept a new client<br/>http_on_read → read a request"]
    C -->|no| D{"Can we write? (EPOLLOUT)"}
    D -->|yes| G["Run write handler (item->on_write):<br/>http_on_write → send the rest of the response"]
    D -->|no| A
    E --> A
    G --> A
    R --> A
```

## 3. Accepting a client, then handling its request

```mermaid
sequenceDiagram
    participant AcceptLoop as Accept loop (reactor_run)
    participant Accept as accept_handler
    participant Worker as Worker event loop
    participant Client as http_on_read / http_on_write

    AcceptLoop->>Accept: EPOLLIN on listener → on_read
    loop keep accepting until accept() returns EAGAIN
        Accept->>Accept: accept() → new client socket
        Accept->>Accept: create per-client state (http_conn_t)<br/>+ handler (reactor_registry[fd])<br/>on_read=http_on_read, on_write=http_on_write
        Accept->>Worker: round-robin → reactor_register(worker epoll_fd, item, EPOLLIN)<br/>→ "tell me when I can read"
    end
    Worker->>Client: EPOLLIN → http_on_read
    Client->>Client: read until full request (\r\n\r\n), parse it,<br/>build response (or error like 400/403/404)
    Client->>Worker: reactor_modify(item, EPOLLOUT)<br/>→ "now tell me when I can write"
    Worker->>Client: EPOLLOUT → http_on_write
    Client->>Client: write() the response, chunk by chunk (EAGAIN → retry)
    Client->>Worker: response sent → reactor_remove()<br/>close connection (Connection: close)
```