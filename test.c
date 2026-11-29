#define _DEFAULT_SOURCE

#include <arena.h>
#include <arpa/inet.h>   // for htons
#include <cws.h>         // for CWS_ERROR_ERRNO, CWS_ERROR_CONNECTION_CLOSED, Cws_Shutdown_How, Cws_Socket
#include <netdb.h>       // for addrinfo, freeaddrinfo, getaddrinfo
#include <netinet/in.h>  // for sockaddr_in
#include <stdint.h>      // for intptr_t
#include <stdio.h>       // for size_t, perror
#include <stdlib.h>      // for EXIT_FAILURE, EXIT_SUCCESS
#include <string.h>      // for memcpy
#include <sys/socket.h>  // for AF_INET, MSG_PEEK, SOCK_STREAM, connect, recv, shutdown, sockaddr, socket
#include <uchar.h>
#include <unistd.h>      // for close, read, write

static int socket_read(void *data, void *buffer, size_t len) {
    int res = read((long int)data, buffer, len);
    if (res < 0) {
      return CWS_ERROR_ERRNO;
    }
    if (res == 0) {
      return CWS_ERROR_CONNECTION_CLOSED;
    }
    return res;
}

static int socket_peek(void *data, void *buffer, size_t len) {
    int res = recv((long int)data, buffer, len, MSG_PEEK);
    if (res < 0) {
      return CWS_ERROR_ERRNO;
    }
    if (res == 0) {
      return CWS_ERROR_CONNECTION_CLOSED;
    }
    return res;
}

static int socket_write(void *data, const void *buffer, size_t len) {
    int res = write((long int)data, buffer, len);
    if (res < 0) {
      return CWS_ERROR_ERRNO;
    }
    if (res == 0) {
      return CWS_ERROR_CONNECTION_CLOSED;
    }
    return res;
}

static int socket_shutdown(void *data, Cws_Shutdown_How how) {
    if (shutdown((long int)data, how) < 0) {
      return CWS_ERROR_ERRNO;
    }
    return 0;
}

static int socket_close(void *data) {
    if (close((long int)data) < 0) {
      return CWS_ERROR_ERRNO;
    }
    return 0;
}

// static const char *s_url = "https://discord.com/api/v10/channels/1218088677700534272/messages";
// static const char *s_url = "https://discord.com/api/v10/channels/1218088677700534272/messages/1570031271676092487/reactions/trolley:1568076038569857204/@me";
// static const char *s_url = "https://discord.com/api/v10/guilds/810048533603680307/emojis";
// static const char *s_url = "https://discord.com/api/v10/guilds/810048533603680307/emojis/1568076038569857204";


static int cws__socket_write_entire_buffer_raw(Cws_Socket socket, const char8_t *buffer, size_t len) {
  const char *buf = buffer;
  while (len > 0) {
    int n = socket.write(socket.data, buf, len);
    if (n < 0) {
      return n;
    }

    buf += n;
    len -= n;
  }
  return 0;
}

static int cws__socket_read_entire_buffer_raw(Cws_Socket socket, char8_t *buffer, size_t len) {
  char *buf = buffer;
  while (0 < len) {
    int n = socket.read(socket.data, buf, len);
    if (n < 0) {
      return n;
    }

    buf += n;
    len -= n;
  }
  return 0;
}


static Cws_Socket cwsSocket = {
  .read     = socket_read,
  .peek     = socket_peek,
  .write    = socket_write,
  .shutdown = socket_shutdown,
  .close    = socket_close,
};

int main() {
  struct addrinfo *addrs;
  if (0 != getaddrinfo("discord.com", nullptr, nullptr, &addrs)) {
    return EXIT_FAILURE;
  }

  struct sockaddr_in server_addr = {};
  for (struct addrinfo *addr = addrs; nullptr != addr; addr = addr->ai_next) {
    if (AF_INET == addr->ai_addr->sa_family && sizeof(server_addr) == addr->ai_addrlen) {
      memcpy(&server_addr, addr->ai_addr, sizeof(server_addr));
      break;
    }
  }

  freeaddrinfo(addrs);

  if (AF_INET != server_addr.sin_family) {
    return EXIT_FAILURE;
  }

  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (0 > server_fd) {
    perror("ERROR: could not create socket");
    return EXIT_FAILURE;
  }

  server_addr.sin_port = htons(80);
  if (0 > connect(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr))) {
    perror("ERROR: server connection failed");
    return 1;
  }

  cwsSocket.data = (void *)(intptr_t)server_fd;


  Cws cws = {
    .client = true,
    .debug = true,
    .socket = cwsSocket
  };
  const char *const content =
  "{\r\n"
  "  \"content\": \"Hello, World!\"\r\n"
  "}\r\n";
  const size_t content_length = strlen(content);

  char8_t *payload = (char8_t *)arena_sprintf(&cws.arena,
    "PUSH /api/v10/channels/1218088677700534272/messages HTTP/1.1\r\n"
    "Host: discord.com\r\n"
    "Authorization: Bot " TOKEN "\r\n"
    "Content-Type: application/json\r\n"
    "Content-Length: %d\r\n"
    "\r\n"
    "%s",
    content_length, content);

  printf("%s\n", payload);

  // int result = cws_send_message(&cws, CWS_MESSAGE_TEXT, payload, strlen((const char *)payload));
  int result = cws__socket_write_entire_buffer_raw(cwsSocket, payload, strlen((const char *)payload));
  printf("%i\n", result);

  //Cws_Message message = {};
  //result = cws_read_message(&cws, &message);
  //printf("%i\n", result);

  //printf("%.*s\n", message.payload_len, message.payload);
  char8_t buf[1024];
  int len = cws__socket_read_entire_buffer_raw(cwsSocket, buf, 1024);
  printf("%i: %.*s\n", len, len, buf);

  return EXIT_SUCCESS;
}
