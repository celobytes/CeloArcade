#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <esp_http_server.h>
#include <unistd.h>
#include "web_assets.h"

// Auto-detect onboard LED and BOOT button across the ESP32 family (4MB+ Flash)
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  static constexpr int  PIN_LED  = 8;     // ESP32-C3 SuperMini onboard LED (active LOW)
  static constexpr int  PIN_BOOT = 9;     // ESP32-C3 BOOT button (active LOW)
  static constexpr bool LED_ACTIVE_LOW = true;
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
  static constexpr int  PIN_LED  = 15;    // ESP32-C6 SuperMini onboard LED
  static constexpr int  PIN_BOOT = 9;     // ESP32-C6 BOOT button (active LOW)
  static constexpr bool LED_ACTIVE_LOW = false;
#elif defined(CONFIG_IDF_TARGET_ESP32S2)
  static constexpr int  PIN_LED  = 15;    // ESP32-S2 Mini onboard LED
  static constexpr int  PIN_BOOT = 0;     // ESP32-S2 BOOT button (active LOW)
  static constexpr bool LED_ACTIVE_LOW = false;
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
  #ifdef LED_BUILTIN
    static constexpr int PIN_LED = LED_BUILTIN;
  #else
    static constexpr int PIN_LED = 48;    // ESP32-S3 SuperMini / DevKit LED
  #endif
  static constexpr int  PIN_BOOT = 0;     // ESP32-S3 BOOT button (active LOW)
  static constexpr bool LED_ACTIVE_LOW = false;
#else
  // Classic ESP32 (WROOM / DevKit / D1 Mini)
  static constexpr int  PIN_LED  = 2;     // Classic ESP32 onboard LED
  static constexpr int  PIN_BOOT = 0;     // Classic ESP32 BOOT button (active LOW)
  static constexpr bool LED_ACTIVE_LOW = false;
#endif

static inline void set_led(bool on) {
  digitalWrite(PIN_LED, (on ^ LED_ACTIVE_LOW) ? HIGH : LOW);
}
static constexpr int MAX_TV_CLIENTS = 4;
static constexpr const char* DEFAULT_STATIC_IP = "192.168.1.200";

Preferences prefs;
httpd_handle_t server = nullptr;

static int tv_fds[MAX_TV_CLIENTS] = {-1, -1, -1, -1};
static int p1_fd = -1;
static int p2_fd = -1;

static bool ap_mode = false;
static bool wifi_configured = false;
static String active_ssid = "";
static String active_ip = "";
static String saved_static_ip = DEFAULT_STATIC_IP;
static uint32_t boot_hold_start = 0;
static bool restart_pending = false;
static uint32_t restart_at_ms = 0;
static String active_pad_mode = "MODE:ARCADE";
static String active_lang = "LANG:pt";
static bool fs_ready = false;

struct WsAsyncMsg {
  int fd;
  size_t len;
  char* data;
};

static void ws_async_worker(void* arg) {
  WsAsyncMsg* msg = static_cast<WsAsyncMsg*>(arg);
  if (server && msg->fd >= 0 && msg->data) {
    httpd_ws_frame_t pkt = {};
    pkt.type = HTTPD_WS_TYPE_TEXT;
    pkt.payload = reinterpret_cast<uint8_t*>(msg->data);
    pkt.len = msg->len;
    httpd_ws_send_frame_async(server, msg->fd, &pkt);
  }
  if (msg->data) free(msg->data);
  free(msg);
}

static void ws_send_text_len(int fd, const char* text, size_t len) {
  if (!server || fd < 0 || !text || len == 0) return;
  if (len > 4096) len = 4096;
  WsAsyncMsg* msg = static_cast<WsAsyncMsg*>(malloc(sizeof(WsAsyncMsg)));
  if (!msg) return;
  msg->data = static_cast<char*>(malloc(len + 1));
  if (!msg->data) {
    free(msg);
    return;
  }
  msg->fd = fd;
  msg->len = len;
  memcpy(msg->data, text, len);
  msg->data[len] = '\0';
  if (httpd_queue_work(server, ws_async_worker, msg) != ESP_OK) {
    free(msg->data);
    free(msg);
  }
}

static void ws_send_text(int fd, const char* text) {
  if (!text) return;
  ws_send_text_len(fd, text, strlen(text));
}

static void broadcast_players_to_tvs() {
  char buf[16];
  snprintf(buf, sizeof(buf), "P:%d:%d", (p1_fd >= 0) ? 1 : 0, (p2_fd >= 0) ? 1 : 0);
  for (int i = 0; i < MAX_TV_CLIENTS; i++) {
    if (tv_fds[i] >= 0) ws_send_text(tv_fds[i], buf);
  }
}

static void broadcast_roms_changed() {
  for (int i = 0; i < MAX_TV_CLIENTS; i++) {
    if (tv_fds[i] >= 0) ws_send_text(tv_fds[i], "ROMS:CHANGED");
  }
}

static void register_tv(int fd) {
  for (int i = 0; i < MAX_TV_CLIENTS; i++) {
    if (tv_fds[i] == fd) return;
  }
  for (int i = 0; i < MAX_TV_CLIENTS; i++) {
    if (tv_fds[i] < 0) {
      tv_fds[i] = fd;
      return;
    }
  }
  tv_fds[0] = fd;
}

static void on_socket_close(httpd_handle_t hd, int sockfd) {
  (void)hd;
  bool pad_changed = false;
  if (p1_fd == sockfd) { p1_fd = -1; pad_changed = true; }
  if (p2_fd == sockfd) { p2_fd = -1; pad_changed = true; }
  for (int i = 0; i < MAX_TV_CLIENTS; i++) {
    if (tv_fds[i] == sockfd) tv_fds[i] = -1;
  }
  close(sockfd);
  if (pad_changed) {
    broadcast_players_to_tvs();
  }
}

static esp_err_t serve_gz_html(httpd_req_t* req, const uint8_t* data, uint32_t len) {
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, reinterpret_cast<const char*>(data), len);
}

static esp_err_t tv_get_handler(httpd_req_t* req) {
  return serve_gz_html(req, TV_HTML_GZ, TV_HTML_GZ_LEN);
}

static esp_err_t pad_get_handler(httpd_req_t* req) {
  return serve_gz_html(req, PAD_HTML_GZ, PAD_HTML_GZ_LEN);
}

static esp_err_t wifi_get_handler(httpd_req_t* req) {
  return serve_gz_html(req, WIFI_HTML_GZ, WIFI_HTML_GZ_LEN);
}

static esp_err_t snes_js_get_handler(httpd_req_t* req) {
  httpd_resp_set_type(req, "application/javascript; charset=utf-8");
  httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
  httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=86400");
  return httpd_resp_send(req, reinterpret_cast<const char*>(SNES_JS_GZ), SNES_JS_GZ_LEN);
}

static esp_err_t nes_js_get_handler(httpd_req_t* req) {
  httpd_resp_set_type(req, "application/javascript; charset=utf-8");
  httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
  httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=86400");
  return httpd_resp_send(req, reinterpret_cast<const char*>(NES_JS_GZ), NES_JS_GZ_LEN);
}

static String url_decode(const String& s) {
  String out;
  out.reserve(s.length());
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '+') {
      out += ' ';
    } else if (c == '%' && i + 2 < s.length()) {
      char hex[3] = { s[i + 1], s[i + 2], 0 };
      out += static_cast<char>(strtol(hex, nullptr, 16));
      i += 2;
    } else {
      out += c;
    }
  }
  return out;
}

static String form_field(const String& body, const char* key) {
  String pat = String(key) + "=";
  int idx = -1;
  if (body.startsWith(pat)) idx = 0;
  else {
    int f = body.indexOf("&" + pat);
    if (f >= 0) idx = f + 1;
  }
  if (idx < 0) return "";
  int start = idx + pat.length();
  int end = body.indexOf('&', start);
  String raw = (end < 0) ? body.substring(start) : body.substring(start, end);
  return url_decode(raw);
}

static String json_escape(const String& s) {
  String out;
  out.reserve(s.length() + 4);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if (static_cast<uint8_t>(c) >= 0x20) out += c;
  }
  return out;
}

static esp_err_t scan_get_handler(httpd_req_t* req) {
  int n = WiFi.scanNetworks(false, false);
  struct Net { String ssid; int32_t rssi; bool open; };
  Net nets[12];
  int count = 0;

  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;
    int32_t r = WiFi.RSSI(i);
    bool op = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN);

    int dup = -1;
    for (int k = 0; k < count; k++) {
      if (nets[k].ssid == s) { dup = k; break; }
    }
    if (dup >= 0) {
      if (r > nets[dup].rssi) { nets[dup].rssi = r; nets[dup].open = op; }
    } else if (count < 12) {
      nets[count++] = { s, r, op };
    }
  }
  WiFi.scanDelete();

  for (int i = 0; i < count - 1; i++) {
    for (int j = i + 1; j < count; j++) {
      if (nets[j].rssi > nets[i].rssi) {
        Net tmp = nets[i];
        nets[i] = nets[j];
        nets[j] = tmp;
      }
    }
  }

  String json = "[";
  for (int i = 0; i < count; i++) {
    if (i > 0) json += ",";
    json += "{\"ssid\":\"" + json_escape(nets[i].ssid) + "\",\"rssi\":" + String(nets[i].rssi) + ",\"open\":" + (nets[i].open ? "true" : "false") + "}";
  }
  json += "]";

  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, json.c_str(), json.length());
}

static esp_err_t wifi_post_handler(httpd_req_t* req) {
  char buf[384];
  int total = req->content_len;
  if (total < 0 || total >= static_cast<int>(sizeof(buf))) total = sizeof(buf) - 1;
  int rec = 0;
  while (rec < total) {
    int r = httpd_req_recv(req, buf + rec, total - rec);
    if (r <= 0) break;
    rec += r;
  }
  buf[rec] = '\0';
  String body(buf);
  String ssid = form_field(body, "ssid");
  String pass = form_field(body, "pass");
  String ip = form_field(body, "ip");
  ip.trim();

  prefs.begin("arcade_wifi", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.putString("ip", ip);
  prefs.end();

  String target = (ssid.length() == 0)
    ? "http://192.168.4.1/"
    : (ip.length() > 0 ? ("http://" + ip + "/") : "http://celoarcade.local/");

  String html = "<!DOCTYPE html><html><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<body style='margin:0;background:#6de89c;color:#1b2236;font-family:Courier New,monospace;display:grid;place-items:center;height:100vh;text-align:center;padding:16px'>"
    "<div style='background:#d9e4f0;border:4px solid #1b2236;padding:22px;max-width:420px;box-shadow:0 8px 0 #1b2236'>"
    "<h2 style='margin-top:0'>SALVO! REINICIANDO...</h2>"
    "<p><b>Aguarde 5 segundos</b> e abra no navegador da TV ou PC:</p>"
    "<p style='background:#1b2236;color:#ffd447;padding:10px;font-weight:bold;font-size:18px'>" + target + "</p>"
    "<p style='font-size:12px'>Tambem disponivel em <b>http://celoarcade.local/</b></p>"
    "</div></body></html>";

  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_send(req, html.c_str(), html.length());

  restart_pending = true;
  restart_at_ms = millis() + 900;
  return ESP_OK;
}

static esp_err_t info_get_handler(httpd_req_t* req) {
  char json[280];
  snprintf(json, sizeof(json),
           "{\"mode\":\"%s\",\"first_run\":%s,\"ssid\":\"%s\",\"ip\":\"%s\",\"static_ip\":\"%s\",\"p1\":%s,\"p2\":%s}",
           ap_mode ? "AP" : "STA",
           wifi_configured ? "false" : "true",
           json_escape(active_ssid).c_str(),
           active_ip.c_str(),
           saved_static_ip.c_str(),
           (p1_fd >= 0) ? "true" : "false",
           (p2_fd >= 0) ? "true" : "false");
  httpd_resp_set_type(req, "application/json");
  return httpd_resp_send(req, json, strlen(json));
}

static esp_err_t ws_handler(httpd_req_t* req) {
  if (req->method == HTTP_GET) {
    return ESP_OK;
  }

  httpd_ws_frame_t pkt = {};
  pkt.type = HTTPD_WS_TYPE_TEXT;
  esp_err_t ret = httpd_ws_recv_frame(req, &pkt, 0);
  if (ret != ESP_OK) return ret;
  if (pkt.len == 0) return ESP_OK;

  char stack_buf[96];
  char* buf = stack_buf;
  bool heap_buf = false;
  if (pkt.len >= sizeof(stack_buf)) {
    if (pkt.len > 4096) {
      uint8_t* tmp = static_cast<uint8_t*>(malloc(pkt.len + 1));
      if (!tmp) return ESP_ERR_NO_MEM;
      pkt.payload = tmp;
      ret = httpd_ws_recv_frame(req, &pkt, pkt.len);
      free(tmp);
      return ret;
    }
    buf = static_cast<char*>(malloc(pkt.len + 1));
    if (!buf) return ESP_ERR_NO_MEM;
    heap_buf = true;
  }

  pkt.payload = reinterpret_cast<uint8_t*>(buf);
  ret = httpd_ws_recv_frame(req, &pkt, pkt.len);
  if (ret != ESP_OK) {
    if (heap_buf) free(buf);
    return ret;
  }
  buf[pkt.len] = '\0';

  int fd = httpd_req_to_sockfd(req);

  if (strcmp(buf, "R:TV") == 0) {
    register_tv(fd);
    char msg[16];
    snprintf(msg, sizeof(msg), "P:%d:%d", (p1_fd >= 0) ? 1 : 0, (p2_fd >= 0) ? 1 : 0);
    httpd_ws_frame_t out = {};
    out.type = HTTPD_WS_TYPE_TEXT;
    out.payload = reinterpret_cast<uint8_t*>(msg);
    out.len = strlen(msg);
    httpd_ws_send_frame(req, &out);
  } else if (strcmp(buf, "R:PAD") == 0) {
    int slot = 0;
    if (p1_fd == fd || p1_fd < 0) { p1_fd = fd; slot = 1; }
    else if (p2_fd == fd || p2_fd < 0) { p2_fd = fd; slot = 2; }
    char reply[8];
    snprintf(reply, sizeof(reply), "S:%d", slot);
    httpd_ws_frame_t out = {};
    out.type = HTTPD_WS_TYPE_TEXT;
    out.payload = reinterpret_cast<uint8_t*>(reply);
    out.len = strlen(reply);
    httpd_ws_send_frame(req, &out);
    ws_send_text(fd, active_pad_mode.c_str());
    ws_send_text(fd, active_lang.c_str());
    broadcast_players_to_tvs();
  } else if (buf[0] == 'B' && buf[1] == ':') {
    for (int i = 0; i < MAX_TV_CLIENTS; i++) {
      if (tv_fds[i] >= 0) ws_send_text_len(tv_fds[i], buf, pkt.len);
    }
  } else if (strncmp(buf, "CMD:", 4) == 0) {
    // Global commands from Phone -> TVs (e.g. CMD:HOME)
    for (int i = 0; i < MAX_TV_CLIENTS; i++) {
      if (tv_fds[i] >= 0) ws_send_text_len(tv_fds[i], buf, pkt.len);
    }
  } else if (buf[0] == 'M' && buf[1] == ':') {
    // ROM upload relay: Phone -> TVs
    for (int i = 0; i < MAX_TV_CLIENTS; i++) {
      if (tv_fds[i] >= 0) ws_send_text_len(tv_fds[i], buf, pkt.len);
    }
  } else if (buf[0] == 'A' && buf[1] == ':') {
    // ROM upload ACK: TV -> Phones
    if (p1_fd >= 0) ws_send_text_len(p1_fd, buf, pkt.len);
    if (p2_fd >= 0) ws_send_text_len(p2_fd, buf, pkt.len);
  } else if (strncmp(buf, "MODE:", 5) == 0) {
    // Controller layout mode (MODE:ARCADE / MODE:SNES)
    active_pad_mode = String(buf);
    if (p1_fd >= 0) ws_send_text_len(p1_fd, buf, pkt.len);
    if (p2_fd >= 0) ws_send_text_len(p2_fd, buf, pkt.len);
  } else if (strncmp(buf, "LANG:", 5) == 0) {
    // Sync language (LANG:pt / LANG:en) across TV and Phones
    active_lang = String(buf);
    if (p1_fd >= 0) ws_send_text_len(p1_fd, buf, pkt.len);
    if (p2_fd >= 0) ws_send_text_len(p2_fd, buf, pkt.len);
    for (int i = 0; i < MAX_TV_CLIENTS; i++) {
      if (tv_fds[i] >= 0) ws_send_text_len(tv_fds[i], buf, pkt.len);
    }
  } else if (buf[0] == 'V' && buf[1] == ':') {
    int player = atoi(buf + 2);
    const char* colon = strchr(buf + 2, ':');
    if (colon) {
      char vmsg[16];
      snprintf(vmsg, sizeof(vmsg), "V:%s", colon + 1);
      if (player == 1 || player == 0) { if (p1_fd >= 0) ws_send_text(p1_fd, vmsg); }
      if (player == 2 || player == 0) { if (p2_fd >= 0) ws_send_text(p2_fd, vmsg); }
    }
  }
  if (heap_buf) free(buf);
  return ESP_OK;
}

static String query_param(httpd_req_t* req, const char* key) {
  size_t qlen = httpd_req_get_url_query_len(req);
  if (qlen == 0 || qlen > 384) return "";
  char qbuf[386];
  if (httpd_req_get_url_query_str(req, qbuf, sizeof(qbuf)) != ESP_OK) return "";
  return form_field(String(qbuf), key);
}

static String sanitize_rom_name(const String& raw) {
  String s = raw;
  int slash = s.lastIndexOf('/');
  if (slash >= 0) s = s.substring(slash + 1);
  int bslash = s.lastIndexOf('\\');
  if (bslash >= 0) s = s.substring(bslash + 1);
  s.trim();
  if (s.endsWith(".gz") || s.endsWith(".GZ")) s = s.substring(0, s.length() - 3);

  int dot = s.lastIndexOf('.');
  if (dot <= 0) return "";
  String base = s.substring(0, dot);
  String ext = s.substring(dot);
  ext.toLowerCase();
  if (ext != ".nes" && ext != ".sfc" && ext != ".smc") return "";

  String clean;
  clean.reserve(48);
  for (size_t i = 0; i < base.length() && clean.length() < 44; i++) {
    char c = base[i];
    if (static_cast<uint8_t>(c) < 0x20 || static_cast<uint8_t>(c) > 0x7E) continue;
    if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
      clean += '_';
    } else {
      clean += c;
    }
  }
  clean.trim();
  if (clean.length() == 0) clean = "game";
  return clean + ext;
}

static esp_err_t roms_list_get_handler(httpd_req_t* req) {
  if (!fs_ready) {
    httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "LittleFS indisponivel");
    return ESP_FAIL;
  }
  size_t total = LittleFS.totalBytes();
  size_t used = LittleFS.usedBytes();
  size_t free_b = (total > used) ? (total - used) : 0;

  String json = "{\"total\":" + String(total) + ",\"used\":" + String(used) + ",\"free\":" + String(free_b) + ",\"roms\":[";
  bool first = true;
  File dir = LittleFS.open("/r");
  if (dir && dir.isDirectory()) {
    File f = dir.openNextFile();
    while (f) {
      if (!f.isDirectory()) {
        String fname = String(f.name());
        int sl = fname.lastIndexOf('/');
        if (sl >= 0) fname = fname.substring(sl + 1);
        bool isGz = fname.endsWith(".gz");
        String disp = isGz ? fname.substring(0, fname.length() - 3) : fname;
        String lower = disp;
        lower.toLowerCase();
        if (lower.endsWith(".nes") || lower.endsWith(".sfc") || lower.endsWith(".smc")) {
          if (!first) json += ",";
          first = false;
          json += "{\"name\":\"" + json_escape(disp) + "\",\"size\":" + String(f.size()) + ",\"gz\":" + (isGz ? "true" : "false") + "}";
        }
      }
      f.close();
      f = dir.openNextFile();
    }
    dir.close();
  }
  json += "]}";

  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, json.c_str(), json.length());
}

static esp_err_t roms_upload_post_handler(httpd_req_t* req) {
  if (!fs_ready) {
    httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "LittleFS indisponivel");
    return ESP_FAIL;
  }
  String name = sanitize_rom_name(query_param(req, "name"));
  if (name.length() == 0) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Nome de ROM invalido");
    return ESP_FAIL;
  }
  bool isGz = (query_param(req, "gz") == "1");
  int remaining = req->content_len;
  if (remaining <= 0) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Arquivo vazio");
    return ESP_FAIL;
  }

  String pathRaw = "/r/" + name;
  String pathGz = pathRaw + ".gz";
  if (LittleFS.exists(pathRaw)) LittleFS.remove(pathRaw);
  if (LittleFS.exists(pathGz)) LittleFS.remove(pathGz);

  size_t total = LittleFS.totalBytes();
  size_t used = LittleFS.usedBytes();
  size_t free_b = (total > used) ? (total - used) : 0;
  if (static_cast<size_t>(remaining) + 8192 > free_b) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Espaco insuficiente no ESP32");
    return ESP_FAIL;
  }

  String targetPath = isGz ? pathGz : pathRaw;
  File f = LittleFS.open(targetPath, FILE_WRITE);
  if (!f) {
    httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Falha ao criar arquivo");
    return ESP_FAIL;
  }

  uint8_t buf[2048];
  size_t written = 0;
  bool ok = true;
  while (remaining > 0) {
    int to_read = remaining > static_cast<int>(sizeof(buf)) ? static_cast<int>(sizeof(buf)) : remaining;
    int r = httpd_req_recv(req, reinterpret_cast<char*>(buf), to_read);
    if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;
    if (r <= 0) {
      ok = false;
      break;
    }
    if (f.write(buf, r) != static_cast<size_t>(r)) {
      ok = false;
      break;
    }
    written += r;
    remaining -= r;
  }
  f.close();

  if (!ok) {
    LittleFS.remove(targetPath);
    httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Falha ao gravar ROM na Flash");
    return ESP_FAIL;
  }

  Serial.printf("[ROM] Salva na Flash: %s (%u bytes)\n", targetPath.c_str(), static_cast<unsigned>(written));
  broadcast_roms_changed();

  String resp = "{\"ok\":true,\"name\":\"" + json_escape(name) + "\",\"size\":" + String(written)
    + ",\"used\":" + String(LittleFS.usedBytes()) + ",\"total\":" + String(LittleFS.totalBytes()) + "}";
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, resp.c_str(), resp.length());
}

static esp_err_t roms_file_get_handler(httpd_req_t* req) {
  if (!fs_ready) {
    httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "LittleFS indisponivel");
    return ESP_FAIL;
  }
  String name = sanitize_rom_name(query_param(req, "name"));
  if (name.length() == 0) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Nome invalido");
    return ESP_FAIL;
  }
  String pathGz = "/r/" + name + ".gz";
  String pathRaw = "/r/" + name;
  bool isGz = false;
  File f;
  if (LittleFS.exists(pathGz)) {
    f = LittleFS.open(pathGz, FILE_READ);
    isGz = true;
  } else if (LittleFS.exists(pathRaw)) {
    f = LittleFS.open(pathRaw, FILE_READ);
  }
  if (!f) {
    httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "ROM nao encontrada");
    return ESP_FAIL;
  }

  httpd_resp_set_type(req, "application/octet-stream");
  if (isGz) httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");

  char buf[2048];
  esp_err_t err = ESP_OK;
  while (f.available()) {
    size_t n = f.read(reinterpret_cast<uint8_t*>(buf), sizeof(buf));
    if (n == 0) break;
    err = httpd_resp_send_chunk(req, buf, n);
    if (err != ESP_OK) break;
  }
  f.close();
  if (err == ESP_OK) {
    err = httpd_resp_send_chunk(req, nullptr, 0);
  }
  return err;
}

static esp_err_t roms_delete_post_handler(httpd_req_t* req) {
  if (!fs_ready) {
    httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "LittleFS indisponivel");
    return ESP_FAIL;
  }
  String name = sanitize_rom_name(query_param(req, "name"));
  if (name.length() == 0) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Nome invalido");
    return ESP_FAIL;
  }
  String pathRaw = "/r/" + name;
  String pathGz = pathRaw + ".gz";
  bool removed = false;
  if (LittleFS.exists(pathGz)) removed = LittleFS.remove(pathGz) || removed;
  if (LittleFS.exists(pathRaw)) removed = LittleFS.remove(pathRaw) || removed;

  if (removed) {
    Serial.printf("[ROM] Deletada da Flash: %s\n", name.c_str());
    broadcast_roms_changed();
  }
  String resp = "{\"ok\":" + String(removed ? "true" : "false")
    + ",\"used\":" + String(LittleFS.usedBytes()) + ",\"total\":" + String(LittleFS.totalBytes()) + "}";
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, resp.c_str(), resp.length());
}

static void start_server() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.max_open_sockets = 7;
  config.max_uri_handlers = 18;
  config.recv_wait_timeout = 30;
  config.send_wait_timeout = 30;
  config.lru_purge_enable = true;
  config.stack_size = 8192;
  config.close_fn = on_socket_close;

  if (httpd_start(&server, &config) != ESP_OK) {
    Serial.println("[HTTP] Falha ao iniciar servidor!");
    return;
  }

  static const httpd_uri_t uri_root = { "/", HTTP_GET, tv_get_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_pad1 = { "/controle", HTTP_GET, pad_get_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_pad2 = { "/c", HTTP_GET, pad_get_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_rom  = { "/rom", HTTP_GET, pad_get_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_wifi = { "/wifi", HTTP_GET, wifi_get_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_snes = { "/snes.min.js", HTTP_GET, snes_js_get_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_nes  = { "/nes.min.js", HTTP_GET, nes_js_get_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_scan = { "/api/scan", HTTP_GET, scan_get_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_wpost = { "/api/wifi", HTTP_POST, wifi_post_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_info = { "/api/info", HTTP_GET, info_get_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_roms_list = { "/api/roms", HTTP_GET, roms_list_get_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_roms_post = { "/api/roms", HTTP_POST, roms_upload_post_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_roms_file = { "/api/roms/file", HTTP_GET, roms_file_get_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_roms_del  = { "/api/roms/delete", HTTP_POST, roms_delete_post_handler, nullptr, false, false, nullptr };
  static const httpd_uri_t uri_ws = { "/ws", HTTP_GET, ws_handler, nullptr, true, false, nullptr };

  httpd_register_uri_handler(server, &uri_root);
  httpd_register_uri_handler(server, &uri_pad1);
  httpd_register_uri_handler(server, &uri_pad2);
  httpd_register_uri_handler(server, &uri_rom);
  httpd_register_uri_handler(server, &uri_wifi);
  httpd_register_uri_handler(server, &uri_snes);
  httpd_register_uri_handler(server, &uri_nes);
  httpd_register_uri_handler(server, &uri_scan);
  httpd_register_uri_handler(server, &uri_wpost);
  httpd_register_uri_handler(server, &uri_info);
  httpd_register_uri_handler(server, &uri_roms_list);
  httpd_register_uri_handler(server, &uri_roms_post);
  httpd_register_uri_handler(server, &uri_roms_file);
  httpd_register_uri_handler(server, &uri_roms_del);
  httpd_register_uri_handler(server, &uri_ws);
  Serial.println("[HTTP] Servidor Web + WebSocket + LittleFS ROMs iniciado na porta 80");
}

static bool try_connect_sta(const String& ssid, const String& pass, const String& staticIpStr, uint32_t timeoutMs) {
  WiFi.disconnect(true);
  delay(80);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);

  IPAddress ip;
  if (staticIpStr.length() > 0 && ip.fromString(staticIpStr)) {
    IPAddress gw(ip[0], ip[1], ip[2], 1);
    IPAddress mask(255, 255, 255, 0);
    WiFi.config(ip, gw, mask, gw);
    Serial.printf("[WiFi] Tentando IP fixo %s...\n", ip.toString().c_str());
  } else {
    WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE);
    Serial.println("[WiFi] Tentando IP automatico (DHCP)...");
  }

  WiFi.begin(ssid.c_str(), pass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - t0) < timeoutMs) {
    set_led((millis() / 120) % 2 == 1);
    delay(60);
  }
  return WiFi.status() == WL_CONNECTED;
}

static void start_wifi() {
  prefs.begin("arcade_wifi", true);
  String ssid = prefs.getString("ssid", "");
  String pass = prefs.getString("pass", "");
  saved_static_ip = prefs.getString("ip", DEFAULT_STATIC_IP);
  prefs.end();
  wifi_configured = (ssid.length() > 0);

  if (ssid.length() > 0) {
    Serial.printf("[WiFi] Conectando em '%s'...\n", ssid.c_str());
    bool ok = try_connect_sta(ssid, pass, saved_static_ip, 8000);
    if (!ok && saved_static_ip.length() > 0) {
      Serial.println("[WiFi] IP fixo nao respondeu, tentando DHCP...");
      ok = try_connect_sta(ssid, pass, "", 6000);
    }
    if (ok) {
      ap_mode = false;
      active_ssid = ssid;
      active_ip = WiFi.localIP().toString();
      MDNS.begin("celoarcade");
      set_led(true);
      Serial.printf("[WiFi] Conectado! TV/PC: http://%s/ (ou http://celoarcade.local/)\n", active_ip.c_str());
      Serial.printf("[WiFi] Controle: http://%s/controle\n", active_ip.c_str());
      return;
    }
    Serial.println("[WiFi] Falhou ao conectar, iniciando Modo AP...");
  }

  ap_mode = true;
  active_ssid = "CELOARCADE";
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);
  IPAddress apIp(192, 168, 4, 1);
  IPAddress apMask(255, 255, 255, 0);
  WiFi.softAPConfig(apIp, apIp, apMask);
  WiFi.softAP(active_ssid.c_str());
  active_ip = WiFi.softAPIP().toString();
  MDNS.begin("celoarcade");
  Serial.printf("[WiFi] Modo AP ativo! Rede: %s (sem senha)\n", active_ssid.c_str());
  Serial.printf("[WiFi] TV/PC: http://%s/\n", active_ip.c_str());
  Serial.printf("[WiFi] Wi-Fi Setup: http://%s/wifi\n", active_ip.c_str());
  Serial.printf("[WiFi] Controle: http://%s/controle\n", active_ip.c_str());
}

static void start_fs() {
  fs_ready = LittleFS.begin(true);
  if (fs_ready) {
    if (!LittleFS.exists("/r")) LittleFS.mkdir("/r");
    Serial.printf("[FS] LittleFS pronto: %u / %u bytes usados\n",
                  static_cast<unsigned>(LittleFS.usedBytes()),
                  static_cast<unsigned>(LittleFS.totalBytes()));
  } else {
    Serial.println("[FS] Falha ao montar LittleFS!");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  set_led(false);
  pinMode(PIN_BOOT, INPUT_PULLUP);

  Serial.begin(115200);
  delay(600);
  Serial.println("\n=== CELO ARCADE ===");

  start_fs();
  start_wifi();
  start_server();
}

void loop() {
  if (restart_pending && millis() >= restart_at_ms) {
    ESP.restart();
  }

  if (digitalRead(PIN_BOOT) == LOW) {
    if (boot_hold_start == 0) boot_hold_start = millis();
    if (millis() - boot_hold_start > 3000) {
      Serial.println("[BOOT] Limpando Wi-Fi salvo e reiniciando em modo AP...");
      prefs.begin("arcade_wifi", false);
      prefs.clear();
      prefs.end();
      for (int i = 0; i < 6; i++) {
        set_led(i % 2 == 1);
        delay(100);
      }
      ESP.restart();
    }
  } else {
    boot_hold_start = 0;
  }

  if (ap_mode) {
    set_led(((millis() / 700) % 2) == 1);
  }
  delay(20);
}
