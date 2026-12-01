#define _DEFAULT_SOURCE

#include <arpa/inet.h>      // for htons
#include <gnutls/gnutls.h>  // for GNUTLS_E_SUCCESS, gnutls_strerror, GNUTLS_E_AGAIN, GNUTLS_E_INTERRUPTED, gnutls_error_is_fatal, gnutls_session_t, GNUTLS_CLIENT, GNUTLS_CRD_CERTIFICATE, GNUTLS_DEFAULT_HANDSHAKE_TIMEOUT, GNUTLS_NAME_DNS, GNUTLS_SHUT_RDWR, gnutls_bye, gnutls_certificate_allocate_credentials, gnutls_certificate_credentials_t, gnutls_certificate_free_credentials, gnutls_certificate_set_x509_system_trust, gnutls_credentials_set, gnutls_deinit, gnutls_handshake, gnutls_handshake_set_timeout, gnutls_init, gnutls_record_recv, gnutls_record_send, gnutls_server_name_set, gnutls_session_set_verify_cert, gnutls_set_default_priority, gnutls_transport_set_int
#include <netdb.h>          // for addrinfo, freeaddrinfo, getaddrinfo
#include <netinet/in.h>     // for sockaddr_in
#include <stdio.h>          // for fprintf, stderr, size_t, stdout, fputc, fputs, printf, putchar, puts
#include <stdlib.h>         // for EXIT_FAILURE, EXIT_SUCCESS
#include <string.h>         // for memcpy
#include <sys/socket.h>     // for AF_INET, SOCK_STREAM, connect, sockaddr, socket
#include <unistd.h>         // for close

static constexpr char DomainName[] = "discord.com";
static constexpr size_t DomainNameLen = sizeof(DomainName) - 1;

static constexpr char MSG[] =
"GET /api/v10/users/@me/guilds HTTP/1.0\r\n"
"Host: discord.com\r\n"
"Authorization: Bot " TOKEN "\r\n"
"\r\n";
static constexpr size_t MSGLen = sizeof(MSG) - 1;


static bool PrintResponse(gnutls_session_t *session) {
  char buffer[2048];
  int ret;
  do {
    ret = gnutls_record_recv(*session, buffer, sizeof(buffer) - 1);
  } while (GNUTLS_E_AGAIN == ret || GNUTLS_E_INTERRUPTED == ret);
  if (0 == ret) {
    puts("Peer has closed the TLS connection\n");
    return false;
  } else if (0 > ret && 0 == gnutls_error_is_fatal(ret)) {
    fprintf(stderr, "Warning: Receiving data failed(%i): %s\n", ret, gnutls_strerror(ret));
  } else if (0 > ret) {
    fprintf(stderr, "Error: Receiving data failed(%i): %s\n", ret, gnutls_strerror(ret));
    return false;
  }

  if (ret > 0) {
    printf("- Received %d bytes:\n", ret);
	for (int i = 0; ret > i; ++i) {
	  fputc(buffer[i], stdout);
    }
	fputs("\n", stdout);
  }

  return true;
}

int main() {
  int result = EXIT_FAILURE;

  gnutls_certificate_credentials_t cred;
  if (GNUTLS_E_SUCCESS != gnutls_certificate_allocate_credentials(&cred)) {
    return result;
  }

  if (0 >= gnutls_certificate_set_x509_system_trust(cred)) {
    goto free_cred;
  }

  gnutls_session_t session;
  if (GNUTLS_E_SUCCESS != gnutls_init(&session, GNUTLS_CLIENT)) {
   goto free_cred;
  }

  if (GNUTLS_E_SUCCESS != gnutls_server_name_set(session, GNUTLS_NAME_DNS, DomainName, DomainNameLen)) {
    goto deinit_session;
  }

  if (GNUTLS_E_SUCCESS != gnutls_set_default_priority(session)) {
    goto deinit_session;
  }

  if (GNUTLS_E_SUCCESS != gnutls_credentials_set(session, GNUTLS_CRD_CERTIFICATE, cred)) {
    goto deinit_session;
  }

  gnutls_session_set_verify_cert(session, DomainName, 0);

  struct addrinfo *addrs;
  if (0 != getaddrinfo(DomainName, nullptr, nullptr, &addrs)) {
    goto deinit_session;
  }

  struct sockaddr_in sockAddr = {};
  for (struct addrinfo *addr = addrs; nullptr != addr; addr = addr->ai_next) {
    if (AF_INET == addr->ai_addr->sa_family && sizeof(sockAddr) == addr->ai_addrlen) {
      memcpy(&sockAddr, addr->ai_addr, sizeof(sockAddr));
      break;
    }
  }

  freeaddrinfo(addrs);

  if (AF_INET != sockAddr.sin_family) {
    goto deinit_session;
  }

  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (-1 == fd) {
    goto deinit_session;
  }

  sockAddr.sin_port = htons(443);
  if (-1 == connect(fd, (struct sockaddr *)&sockAddr, sizeof(sockAddr))) {
    goto close_socket;
  }

  gnutls_transport_set_int(session, fd);
  gnutls_handshake_set_timeout(session, GNUTLS_DEFAULT_HANDSHAKE_TIMEOUT);

  int ret;
  do {
    ret = gnutls_handshake(session);
  } while (GNUTLS_E_SUCCESS != ret && 0 == gnutls_error_is_fatal(ret));
  if (GNUTLS_E_SUCCESS != ret) {
   fprintf(stderr, "Error: Handshake failed(%i): %s\n", ret, gnutls_strerror(ret));
   goto close_socket;
  }

  do {
    ret = gnutls_record_send(session, MSG, MSGLen);
  } while (GNUTLS_E_AGAIN == ret || GNUTLS_E_INTERRUPTED == ret);
  if (0 > ret) {
    fprintf(stderr, "Error: Sending data failed(%i): %s\n", ret, gnutls_strerror(ret));
    goto close_socket;
  }

  if (!PrintResponse(&session)) {
    goto close_socket;
  }
  putchar('\n');
  if (!PrintResponse(&session)) {
    goto close_socket;
  }

  if (GNUTLS_E_SUCCESS != gnutls_bye(session, GNUTLS_SHUT_RDWR)) {
    goto close_socket;
  }

  result = EXIT_SUCCESS;

close_socket:
  close(fd);

deinit_session:
  gnutls_deinit(session);

free_cred:
  gnutls_certificate_free_credentials(cred);

  return result;
}
