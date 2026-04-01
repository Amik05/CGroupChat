#include <arpa/inet.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <unistd.h>

#pragma pack(push, 1)
typedef struct {
  uint8_t flag;
  uint32_t ip;
  uint16_t port;
  char content[1017];
} msg_in;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct {
  uint8_t flag;
  char content[1023];
} msg_out;
#pragma pack(pop)

// Conversion
int convert(uint8_t *buf, ssize_t buf_size, char *str, ssize_t str_size) {
  if (buf == NULL || str == NULL || buf_size <= 0 ||
      str_size < (buf_size * 2 + 1)) {
    return -1;
  }

  for (int i = 0; i < buf_size; i++) {
    sprintf(str + i * 2, "%02X", buf[i]);
  }
  str[buf_size * 2] = '\0';
  return 0;
}

// Global variables for sender thread and receive
int sock_fd;
int msg_num;

void *sender(void *arg) {

  for (int i = 0; i < msg_num; i++) {
    // Generate random msg
    uint8_t buf[10];
    char str[10 * 2 + 1];
    getentropy(buf, 10);
    if (convert(buf, sizeof(buf), str, sizeof(str)) != 0) {
      exit(EXIT_FAILURE);
    }

    msg_out sent_msg;

    sent_msg.flag = 0;
    snprintf(sent_msg.content, sizeof(sent_msg.content), "%s\n", str);

    if (write(sock_fd, &sent_msg, 1 + strlen(sent_msg.content)) == -1) {
      perror("write");
    }
  }

  // Send the terminating msg
  msg_out terminate_msg = {1, "\n"};
  if (write(sock_fd, &terminate_msg, 2) == -1) {
    perror("write");
  }
  return NULL;
}

// Main
int main(int argc, char *argv[]) {

  // Create socket
  sock_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (sock_fd == -1) {
    perror("socket");
  }

  // Populate struct
  char *ADDR = argv[1];
  int PORT = atoi(argv[2]);

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(PORT);
  if (inet_pton(AF_INET, ADDR, &addr.sin_addr) <= 0) {
    perror("inet_pton");
  }

  // Connect
  int res = connect(sock_fd, (struct sockaddr *)&addr, sizeof(addr));
  if (res == -1) {
    perror("connect");
  }

  // Send msgs thread
  msg_num = atoi(argv[3]);
  pthread_t send_thread;
  pthread_create(&send_thread, NULL, sender, NULL);

  // Receive msgs
  char *filename = argv[4];
  FILE *log = fopen(filename, "w");

  msg_in rec_msg;
  while (1) {
    // Read flag
    if (read(sock_fd, &rec_msg.flag, 1) != 1) {
      perror("Read flag");
      break;
    }

    // Terminating flag
    if (rec_msg.flag == 1) {
      break;
    }

    // read ip
    if (read(sock_fd, &rec_msg.ip, 4) != 4) {
      perror("Ip recv");
      break;
    }

    // read port
    if (read(sock_fd, &rec_msg.port, 2) != 2) {
      perror("Port recv");
      break;
    }

    // Read one byte at a time
    char byte;
    int index = 0;
    while (1) {

      if (read(sock_fd, &byte, 1) != 1) {
        perror("Content read");
        break;
      }
      rec_msg.content[index] = byte;
      index++;
      if (byte == '\n') {
        break;
      }
    }
    // convert IP
    char ip_str[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &rec_msg.ip, ip_str, INET_ADDRSTRLEN);

    // Print to log file
    fprintf(log, "%-15s%-10u%s", ip_str, ntohs(rec_msg.port), rec_msg.content);
    fflush(log);
  }

  pthread_join(send_thread, NULL);
  fclose(log);
  close(sock_fd);
  return 0;
}
