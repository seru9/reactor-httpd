# http project
The motivation for this project was purely educational. Implementation of http server allowed me to revise the material of Operating systems college course and C in general.

### Event I/O multiplexing 
Server uses epoll (specific only to Linux kernel) - the most effiecient way to monitor multiple descriptors without really blocking the processes. 
Instead of continuously checking every descriptor (_polling_), `epoll` delegates descriptor tracking directly to the operating system kernel. When network activity occurs (such as an incoming TCP packet), the network card hardware triggers an interrupt.
For now it's only level-triggered (default safer way ~ less effiecient).

### Server type thoughts 
Why not thread-per-connection so that any clients were concurrently dealt?
Memory: 
Even though the heap is shared among thread, each thread requires a stack (typically 2MB-8MB). 10k threads equals ~20GB-80GB of RAM **just** for stacks.

[Context Switching](https://www.geeksforgeeks.org/operating-systems/context-switch-in-operating-system/):
The OS Scheduler must juggle thousands of threads. The CPU spends more time switching tasks (saving/restoring registers) than doing actual work.

Still one threaded event-driven servers might also no be the solution, for sure we need to use epoll but one thread is not enough.

### Server type solution
We use thread_pool. Using `fork` requires little work. But it’s better to use Posix Thread (`pthread_create()`).

Possible Solution #1 EPOLLET | EPOLLONESHOT
Shared epoll among all thread. Edge-triggered mode delivers events only when changes occur on the monitored file descriptor. Each change is delivered to a single thread chosen by the kernel. `EPOLLONESHOT` allows to avoid splitting chunks of the same stream between multiple threads. After I/O is done, the chosen thread must re-arm it with `EPOLL_CTL_MOD`(_"I am done processing I/O on this socket. You can resume monitoring it and alert me when the next event happens."_)

**BUT It does not scale out `accept()` at all. No other thread may accept while the socket is disarmed.**

**Solution**:
Have independent epoll instances in each worker. Dedicated acceptor thread assigns accepted clients to one of workers in a round-robin fashion via thread-safe `epoll_ctl_add()` into worker's epoll instance.

Also Epoll loop can be very long and have performace issues that's why we use REACTOR_PATTERN. 
![[Pasted image 20260827184205.png]]
[source](https://medium.com/codetodeploy/the-reactor-pattern-event-demultiplexing-and-synchronous-i-o-handling-7c373fe3c08e)
### Structs
1) `handler_t` object that consist of `fd`, `on_read`, `on_write` and `app_data`. Dispatcher sends any event to the handler that knows what to with it next.
2) `htto_conn_t` before there was only `http_request` (we though of our connection that it's stateless in some sense).
   Consists of `fd, read_buf[], read_len, char method[], char path[], char protocol[], char response[], size_t reponse_len, size_t reponse_sent`.
3) `worker_ctx_t` is one thread that runs its own reactor loop on its own epoll instance. Contains `id`, `epoll_fd`, `pthread_t id`. Why need of worker? Only worker knows what is his epoll_fd so which reactor loop he is in. So we need to know epoll_fd so that we can f.e reactor_modify / reactor_remove. reactor_remove = "this fd's life is over — remove from epoll, close the socket, forget it."

### Common mistakes
**Socket Cleanup:** If the browser closes the socket while your server is still trying to write to it (`s_send_reponse`), your process receives a `SIGPIPE` signal or a `read_by_1_byte` returning EOF. Solution `sethandler(SIG_IGN, SIGPIPE)`

### Further Comments
Accepting thousands incoming connections per second is more tricky. Single accepting socket with its backlog is a bottleneck.
That's why:
For modern kernel Linux (3.9+), new feature emerged SO_REUSEPORT it's socker option that allows many threads/processes to bind to the same ip and port, so that the kernel is responsible for even managment of packets to threads.

Solution: Get rid of accepting thread - and make all the workers equally accept and do the work