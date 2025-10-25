#include <arpa/inet.h>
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

typedef struct {
  struct sockaddr_in *address;
  socklen_t address_size;
  int socketfd;
} SOCKETINFO;

typedef struct {
  SOCKETINFO *transmitter;
  GList *receivers;
} Session;

extern GList *sessions;

void recvPayloadBlocking(int localPort, void (*func)(uint8_t[], ssize_t));

void print_hex(const uint8_t *buf, size_t len);

void socket_event_loop();
