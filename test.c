#include <mongoose.h>

// static const char *s_url = "https://discord.com/api/v10/channels/1218088677700534272/messages";
static const char *s_url = "https://discord.com/api/v10/channels/1218088677700534272/messages/1570031271676092487/reactions/trolley:1568076038569857204/@me";
// static const char *s_url = "https://discord.com/api/v10/guilds/810048533603680307/emojis";
// static const char *s_url = "https://discord.com/api/v10/guilds/810048533603680307/emojis/1568076038569857204";

static void fn(struct mg_connection *c, int ev, void *ev_data) {
  if (ev == MG_EV_CONNECT) {
    struct mg_tls_opts opts = { .ca = mg_unpacked("cacert.pem") };
    mg_tls_init(c, &opts);

    const char *const content =
              "{"
              "  \"content\": \"Hello, World!\""
              "}";
    const size_t content_length = strlen(content);

    struct mg_str host = mg_url_host(s_url);
    // Send request
    mg_printf(c,
              "PUT %s HTTP/1.0\r\n"
              "Host: %.*s\r\n"
              "Authorization: Bot " TOKEN "\r\n"
              //"Content-Type: application/json\r\n"
              //"Content-Length: %d\r\n"
              "\r\n",
              mg_url_uri(s_url), (int) host.len, host.buf, content_length);
    //mg_send(c, content, content_length);
  } if (ev == MG_EV_HTTP_MSG) {
    struct mg_http_message *hm = (struct mg_http_message *) ev_data;
    printf("%.*s", (int) hm->message.len, hm->message.buf);
  }
}

int main() {
  struct mg_mgr mgr;
  mg_mgr_init(&mgr);

  mg_http_connect(&mgr, s_url, fn, NULL);

  for (;;) mg_mgr_poll(&mgr, 1000);

  mg_mgr_free(&mgr);
}
