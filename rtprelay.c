#include "rtprelay.h"
#include <arpa/inet.h>
#include <event2/event.h>
#include <glib.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

GList *sessions = NULL;

void info(char *value) { printf("%s", value); }

void print_hex(const uint8_t *buf, size_t len) {
  for (size_t i = 0; i < len; i++) {
    printf("%02X ", buf[i]); // two-digit uppercase hex
    if ((i + 1) % 16 == 0)   // optional: newline every 16 bytes
      printf("\n");
  }
  if (len % 16 != 0)
    printf("\n");
}

struct sockaddr_in *build_udp_sockaddress(char host[], int port) {
  struct sockaddr_in *origin_address = g_malloc(sizeof(struct sockaddr_in));

  memset(origin_address, 0, sizeof(*origin_address));
  origin_address->sin_family = AF_INET;
  if (host == NULL)
    origin_address->sin_addr.s_addr =
        htonl(INADDR_ANY); // listen on all interfaces
  else
    inet_pton(AF_INET, host, &origin_address->sin_addr);

  origin_address->sin_port = htons(port);

  return origin_address;
}

SOCKETINFO *build_udp_socket(char host[], int port, int dobind) {
  int socketfd;
  SOCKETINFO *socketinfo = g_malloc(sizeof(SOCKETINFO));
  socketfd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);
  if (socketfd < 0)
    printf("ERROR opening socket\n");
  info("socket created ok");
  struct sockaddr_in *origin_address = build_udp_sockaddress(host, port);
  info("address built ok");

  if (dobind == 1 && bind(socketfd, (struct sockaddr *)origin_address,
                          sizeof(*origin_address)) < 0)
    printf("Failed to bind\n");
  socketinfo->address = origin_address;
  socketinfo->socketfd = socketfd;
  socketinfo->address_size = sizeof(*(socketinfo->address));
  return socketinfo;
}

void recvPayloadBlocking(int localPort, void (*func)(uint8_t[], ssize_t)) {
  ssize_t receiveResult;
  uint8_t buf[2048];

  SOCKETINFO *socketInfo = build_udp_socket(NULL, localPort, 1);
  while (1) {
    printf("Entering reading loop\n");
    receiveResult = recvfrom(socketInfo->socketfd, buf, sizeof(buf), 0,
                             (struct sockaddr *)&socketInfo->address,
                             &socketInfo->address_size);
    if (receiveResult < 0)
      perror("ERROR in recvfrom\n");

    printf("Received %zd bytes from %s:%d\n", receiveResult,
           inet_ntoa(socketInfo->address->sin_addr),
           ntohs(socketInfo->address->sin_port));
    func(buf, receiveResult);

    // print_hex(buf, 2048);
  }
}

int establish_udp_receiver(const char *hostname, int port, const uint8_t *data,
                           size_t len) {
  int sockfd;
  struct sockaddr_in server_addr;
  struct hostent *server;

  // Resolve hostname
  server = gethostbyname(hostname);
  if (!server) {
    fprintf(stderr, "ERROR: No such host: %s\n", hostname);
    return -1;
  }

  // Create UDP socket
  sockfd = socket(AF_INET, SOCK_DGRAM, 0);
  if (sockfd < 0) {
    perror("ERROR opening socket");
    return -1;
  }

  // Build server address
  memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;
  memcpy(&server_addr.sin_addr.s_addr, server->h_addr_list[0],
         server->h_length);
  server_addr.sin_port = htons(port);

  // Send data
  return 0;
}

int transmit_data(int sockfd, struct sockaddr_in *dest_addr, uint8_t data[],
                  int len) {
  ssize_t sent_bytes = sendto(sockfd, data, len, 0,
                              (struct sockaddr *)dest_addr, sizeof(*dest_addr));
  if (sent_bytes < 0) {
    perror("ERROR sending data");
    close(sockfd);
    return -1;
  }
  printf("Sent %zd bytes to %s:%d\n", sent_bytes,
         inet_ntoa(dest_addr->sin_addr), ntohs(dest_addr->sin_port));
  return 1;
}

void read_handler(evutil_socket_t fd, short what, void *arg) {
  Session *session = (Session *)arg;
  uint8_t buf[65536];

  int receiveResult = recvfrom(fd, buf, sizeof(buf), 0, NULL, NULL);
  if (receiveResult < 0) {
    perror("recvfrom failed");
    return; // don't use buf or length if recvfrom failed
  }

  print_hex(buf, receiveResult);
  GList *current = session->receivers;
  while (current != NULL) {
    SOCKETINFO *receiver = (SOCKETINFO *)current->data;
    transmit_data(receiver->socketfd, receiver->address, buf, receiveResult);
    current = current->next;
  }
}

void session_new() {
  Session *session = g_malloc(sizeof(Session));
  session->transmitter = build_udp_socket(NULL, 9003, 1);
  session->receivers = NULL;
  session->receivers =
      g_list_append(session->receivers, build_udp_socket("127.0.0.1", 9005, 0));
  session->receivers =
      g_list_append(session->receivers, build_udp_socket("127.0.0.1", 9007, 0));
  sessions = g_list_append(sessions, session);
}

void socket_event_loop() {
  struct event *read_event;

  struct event_base *base = event_base_new();
  if (base == NULL) {
    perror("Couldn't create the event base");
    return;
  }
  session_new();
  Session *session = (Session *)sessions->data;
  read_event = event_new(base, session->transmitter->socketfd,
                         EV_READ | EV_PERSIST, read_handler, session);
  event_add(read_event, NULL);
  event_base_dispatch(base);
}
