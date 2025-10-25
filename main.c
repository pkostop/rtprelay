#include "rtprelay.h"
#include <stddef.h>
#include <stdint.h>

void onReceive(uint8_t *payload, ssize_t length) { print_hex(payload, length); }

int main(int argc, char *argv[]) {
  // recvPayloadBlocking(9003, onReceive);
  socket_event_loop();
}
