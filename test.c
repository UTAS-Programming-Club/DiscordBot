#define _DEFAULT_SOURCE

#include <arpa/inet.h>      // for htons
#include <cJSON.h>          // for cJSON, cJSON_GetObjectItemCaseSensitive, cJSON_IsString, cJSON_ArrayForEach, cJSON_Delete, cJSON_GetErrorPtr, cJSON_GetStringValue, cJSON_ParseWithLength
#include <gnutls/gnutls.h>  // for GNUTLS_E_SUCCESS, gnutls_strerror, GNUTLS_E_AGAIN, GNUTLS_E_INTERRUPTED, gnutls_error_is_fatal, gnutls_session_t, GNUTLS_CLIENT, GNUTLS_CRD_CERTIFICATE, GNUTLS_DEFAULT_HANDSHAKE_TIMEOUT, GNUTLS_NAME_DNS, GNUTLS_SHUT_RDWR, gnutls_bye, gnutls_certificate_allocate_credentials, gnutls_certificate_credentials_t, gnutls_certificate_free_credentials, gnutls_certificate_set_x509_system_trust, gnutls_credentials_set, gnutls_deinit, gnutls_handshake, gnutls_handshake_set_timeout, gnutls_init, gnutls_record_recv, gnutls_record_send, gnutls_server_name_set, gnutls_session_set_verify_cert, gnutls_set_default_priority, gnutls_transport_set_int
#include <http.h>           // for http_funcs, http_data, http_free, http_init, http_iserror, http_roundtripper
#include <netdb.h>          // for addrinfo, freeaddrinfo, getaddrinfo
#include <netinet/in.h>     // for sockaddr_in
#include <stdio.h>          // for stderr, size_t, fprintf, fputs, printf, puts
#include <stdlib.h>         // for free, realloc, EXIT_FAILURE, EXIT_SUCCESS
#include <string.h>         // for memcpy
#include <sys/socket.h>     // for AF_INET, SOCK_STREAM, connect, sockaddr, socket
#include <unistd.h>         // for close

static constexpr char DomainName[] = "discord.com";
static constexpr size_t DomainNameLen = sizeof(DomainName) - 1;

static constexpr char GetRequestHeaders[] =
  "GET %s HTTP/1.1\r\n"
  "Host: discord.com\r\n"
  "Authorization: Bot " TOKEN "\r\n"
  "\r\n";

static constexpr char PostRequestHeaders[] =
  "POST %s HTTP/1.1\r\n"
  "Host: discord.com\r\n"
  "Authorization: Bot " TOKEN "\r\n"
  "Content-Type: application/json\r\n"
  "Content-Length: %zi\r\n"
  "\r\n"
  "%s";

static constexpr char MessageJson[] =
  "{\r\n"
  "  \"content\": \"This is a test!\"\r\n"
  "}\r\n";
static constexpr size_t MessageJsonLen = sizeof(MessageJson) - 1;


static bool SendRequest(
  gnutls_session_t *const session, const char *const request, size_t requestLen
) {
  int ret;
  do {
    ret = gnutls_record_send(*session, request, requestLen);
  } while (GNUTLS_E_AGAIN == ret || GNUTLS_E_INTERRUPTED == ret);
  if (0 > ret) {
    fprintf(stderr, "Error: Sending data failed(%i): %s\n", ret, gnutls_strerror(ret));
    return false;
  }

  return true;
}

static bool SendGetRequest(gnutls_session_t *const session, const char *const url) {
  int bufferLen = snprintf(nullptr, 0, GetRequestHeaders, url);
  if (0 > bufferLen) {
    return false;
  }

  char buffer[bufferLen + 1];
  if (bufferLen != snprintf(buffer, sizeof(buffer), GetRequestHeaders, url)) {
    return false;
  }

  return SendRequest(session, buffer, bufferLen);
}

static bool SendPostRequest(
  gnutls_session_t *const session, const char *const url,
  const char *const jsonBody, const size_t jsonBodyLen
) {
  int bufferLen = snprintf(nullptr, 0, PostRequestHeaders, url, jsonBodyLen, jsonBody);
  if (0 > bufferLen) {
    return false;
  }

  char buffer[bufferLen + 1];
  if (bufferLen !=
        snprintf(buffer, sizeof(buffer), PostRequestHeaders, url, jsonBodyLen, jsonBody)
  ) {
    return false;
  }

  int ret;
  do {
    ret = gnutls_record_send(*session, buffer, bufferLen);
  } while (GNUTLS_E_AGAIN == ret || GNUTLS_E_INTERRUPTED == ret);
  if (0 > ret) {
    fprintf(stderr, "Error: Sending data failed(%i): %s\n", ret, gnutls_strerror(ret));
    return false;
  }

  return true;
}



struct String {
  size_t len;  // Character count
  size_t size; // Allocation size
  char *str;
};

static void *HttpResponseRealloc(void *const, void *const ptr, const int size) {
  if (0 == size) {
    free(ptr);
    return nullptr;
  }
  return realloc(ptr, size);
}

// TODO: Make sure this is correct
static void HttpResponseBody(void *const bodyPtr, const char *const chunk, const int len) {
  struct String *body = bodyPtr;
  const size_t newLen = body->len + len;
  if (newLen >= body->size) {
    const size_t newSize = newLen + 1024;
    char *newStr = realloc(body->str, newLen + newSize);
    // TODO: Improve
    if (nullptr == newStr) {
      return;
    }

    body->str = newStr;
    body->size = newSize;
  }

  memcpy(body->str + body->len, chunk, len);
  body->len = newLen;
}

static void HttpResponseHeader(
  void *const, const char *const key, const int keyLen, const char *const value, const int valueLen
) {
  // TODO: Use
  printf("Header: %.*s = %.*s\n", keyLen, key, valueLen, value);
}

static void HttpResponseCode(void *const, const int code) {
  // TODO: Use
  printf("Response code: %i\n", code);
}

static const struct http_funcs HttpResponseFuncs = {
  HttpResponseRealloc,
  HttpResponseBody,
  HttpResponseHeader,
  HttpResponseCode
};

static const char *PrintResponse(gnutls_session_t *const session, size_t *strLen) {
  bool result = false;

  struct String body = {};
  struct http_roundtripper rt;
  http_init(&rt, HttpResponseFuncs, &body);

  bool needChunk = true;
  char buffer[2048];
  while (needChunk) {
    int ret;
    do {
      ret = gnutls_record_recv(*session, buffer, sizeof(buffer));
    } while (GNUTLS_E_AGAIN == ret || GNUTLS_E_INTERRUPTED == ret);
    if (0 == ret) {
      fputs("Warning: Peer has closed the TLS connection\n", stderr);
      goto free_rt;
    } else if (0 > ret && 0 == gnutls_error_is_fatal(ret)) {
      fprintf(stderr, "Warning: Receiving data failed(%i): %s\n", ret, gnutls_strerror(ret));
    } else if (0 > ret) {
      fprintf(stderr, "Error: Receiving data failed(%i): %s\n", ret, gnutls_strerror(ret));
      goto free_rt;
    }

    const char *data = buffer;
    while (needChunk && 0 < ret) {
      int read;
      needChunk = http_data(&rt, data, ret, &read);
      ret -= read;
      data += read;
    }
  }

  if (http_iserror(&rt)) {
    fprintf(stderr, "Error: Parsing data failed\n");
    goto free_rt;
  }

  result = true;

free_rt:
  http_free(&rt);

  if (!result) {
    free(body.str);
  }

  *strLen = body.len;
  return result ? body.str : nullptr;
}


#define JSON_CHECK(obj)                        \
  if (nullptr == obj) {                        \
    fputs("Error: Processing json\n", stderr); \
    goto free_root;                            \
  }

static bool ProcessBody(size_t len, const char body[static len]) {
  bool result = false;
  cJSON *const rootObj = cJSON_ParseWithLength(body, len);
  if (nullptr == rootObj) {
    const char *const error = cJSON_GetErrorPtr();
    if (nullptr == error) {
      fprintf(stderr, "Error: Processing json: %s\n", error);
    }
    goto free_root;
  }

  const cJSON *guildObj;
  cJSON_ArrayForEach(guildObj, rootObj) {
    const cJSON *nameObj = cJSON_GetObjectItemCaseSensitive(guildObj, "nick");
    JSON_CHECK(nameObj)

    if (!cJSON_IsString(nameObj)) {
      const cJSON *const userObj = cJSON_GetObjectItemCaseSensitive(guildObj, "user");
      JSON_CHECK(userObj);

      nameObj = cJSON_GetObjectItemCaseSensitive(userObj, "global_name");
      JSON_CHECK(nameObj)

      if (!cJSON_IsString(nameObj)) {
        nameObj = cJSON_GetObjectItemCaseSensitive(userObj, "username");
        JSON_CHECK(nameObj)
      }
    }

    const char *const name = cJSON_GetStringValue(nameObj);
    JSON_CHECK(name);

    puts(name);
  }

  result = true;

free_root:
  cJSON_Delete(rootObj);

  return result;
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

  SendGetRequest(&session, "/api/v10/guilds/810048533603680307/members?limit=1000");

  size_t bodyLen;
  const char *body = PrintResponse(&session, &bodyLen);
  if (nullptr == body) {
    goto close_socket;
  }

  if (!ProcessBody(bodyLen, body)) {
    goto close_socket;
  }

  SendPostRequest(
    &session, "/api/v10/channels/1218088677700534272/messages", MessageJson, MessageJsonLen
  );

  body = PrintResponse(&session, &bodyLen);
  if (nullptr == body) {
    goto close_socket;
  }
  puts(body);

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
