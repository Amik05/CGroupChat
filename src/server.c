#include <arpa/inet.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#define LISTEN_BACKLOG 32
#define MAX_EVENTS 10

#pragma pack(push, 1)
typedef struct {
  uint8_t flag;
  uint32_t ip;
  uint16_t port;
  char content[1017];
} msg_out;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct {
  uint8_t flag;
  char content[1023];
} msg_in;
#pragma pack(pop)

// Clients tracker
int client_fds[500];
int client_count = 0;

void add_client(int fd) {
  client_fds[client_count] = fd;
  client_count++;
}

void remove_client(int fd) {
  for (int i = 0; i < client_count; i++) {
    if (client_fds[i] == fd) {
      client_fds[i] = client_fds[client_count - 1];
      client_count--;
      break;
    }
  }
}

int main(int argc, char *argv[]) {
  // Create socket
  int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (socket_fd == -1) {
    perror("socket");
  }

  // Populate struct
  int PORT = atoi(argv[1]);
  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(PORT);
  addr.sin_addr.s_addr = htonl(INADDR_ANY);

  // Bind socket
  if (bind(socket_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
    perror("bind");
  }

  // Listen
  if (listen(socket_fd, LISTEN_BACKLOG) == -1) {
    perror("listen");
  }

  // Create epoll
  int epoll_fd = epoll_create1(0);
  if (epoll_fd == -1) {
    perror("epoll_create1");
  }

  struct epoll_event ev, events[MAX_EVENTS];
  ev.events = EPOLLIN;
  ev.data.fd = socket_fd;
  if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, socket_fd, &ev) == -1) {
    perror("epoll_ctl");
  }

  // Event Loop
  while (1) {
    int num_fds = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
    if (num_fds == -1) {
      perror("epoll_wait");
    }

    for (int i = 0; i < num_fds; i++) {
      // Server ready to accept a client
      if (events[i].data.fd == socket_fd) {
        socklen_t addrlen = sizeof(struct sockaddr_in);
        struct sockaddr_in remote_addr;
        memset(&remote_addr, 0, sizeof(struct sockaddr_in));
        int client_fd =
            accept(socket_fd, (struct sockaddr *)&remote_addr, &addrlen);

        // Set O_NONBLOCK;
        int flags = fcntl(client_fd, F_SETFL, 0);
        if (flags == -1) {
          perror("fcntl");
        }

        ev.events = EPOLLIN;
        ev.data.fd = client_fd;

        if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &ev) == -1) {
          perror("epoll_ctl: conn_sock");
          exit(EXIT_FAILURE);
        }

        // Add to client to track
        add_client(client_fd);

      } else {
        // Server Reads client messages
        msg_in sent_msg;
        int cfd = events[i].data.fd;
        // Read flag
        if (read(cfd, &sent_msg.flag, 1) != 1) {
          // printf("READ ERROFLAG\n");
          perror("Read flag");
          close(cfd);
          remove_client(cfd);
          break;
        }

        // Termination flag
        if (sent_msg.flag == 1) {
          uint8_t type = 1;
          char term = '\n';
          write(cfd, &type, 1);
          write(cfd, &term, 1);

          close(cfd);
          // Remove client from trakcer
          remove_client(cfd);
          goto terminate;
        }

        // Read message
        int index = 0;
        char byte;
        while (1) {
          // printf("reading\n");
          read(cfd, &byte, 1);
          sent_msg.content[index] = byte;
          index++;
          if (byte == '\n') {
            break;
          }
        }

        // Send messages to group chat
        msg_out group_msg;
        group_msg.flag = 0;

        // Get ip and port of client
        struct sockaddr_in cfd_addr;
        socklen_t len = sizeof(cfd_addr);
        getpeername(cfd, (struct sockaddr *)&cfd_addr, &len);
        group_msg.ip = cfd_addr.sin_addr.s_addr;
        group_msg.port = cfd_addr.sin_port;
        snprintf(group_msg.content, sizeof(group_msg.content), "%s",
                 sent_msg.content);

        // Send messages to the group chat
        int msg_len = 1 + 4 + 2 + strlen(group_msg.content);
        for (int j = 0; j < client_count; j++) {
          if (write(client_fds[j], &group_msg, msg_len) != msg_len) {
            perror("write");
          }
        }
      }
    }
  }
terminate:
  close(socket_fd);
  return 0;
}
