// Serial output mirrored into a RAM ring buffer and served over HTTP.
#pragma once

#include <Arduino.h>
#if defined(ESP8266)
  #include <ESP8266WebServer.h>
  typedef ESP8266WebServer LogWebServer;
#elif defined(ESP32)
  #include <WebServer.h>
  typedef WebServer LogWebServer;
#else
  #error "RemoteLog supports ESP8266 and ESP32 only"
#endif

#define LOG_BUFFER_SIZE 4096

static const char LOG_PAGE[] PROGMEM = R"html(<!DOCTYPE html>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Serial monitor</title>
<style>
body{margin:0;background:#111;color:#ddd;font:13px monospace}
header{position:sticky;top:0;background:#222;padding:8px}
pre{margin:0;padding:8px;white-space:pre-wrap;word-break:break-all}
</style>
<header><label><input type="checkbox" id="follow" checked> autoscroll</label> <span id="state"></span></header>
<pre id="log"></pre>
<script>
let next = 0, boot = null;
async function poll() {
  try {
    const r = await fetch('log?from=' + next, {signal: AbortSignal.timeout(5000)});
    if (!r.ok) throw new Error(r.status);
    const id = r.headers.get('X-Boot');
    if (boot !== null && id !== boot) {
      boot = id; next = 0;
      log.append('\n--- device restarted ---\n');
    } else {
      boot = id; next = Number(r.headers.get('X-Next'));
      const text = await r.text();
      if (text) {
        log.append(text);
        while (log.childNodes.length > 500) log.firstChild.remove();
        if (follow.checked) scrollTo(0, document.body.scrollHeight);
      }
    }
    state.textContent = 'connected';
  } catch (e) {
    state.textContent = 'disconnected';
  }
  setTimeout(poll, 1000);
}
poll();
</script>
)html";

class RemoteLog : public Print {
 public:
  using Print::write;

  size_t write(uint8_t c) override {
    buffer[total++ % LOG_BUFFER_SIZE] = c;
    return Serial.write(c);
  }

  size_t write(const uint8_t *data, size_t size) override {
    for (size_t i = 0; i < size; i++) buffer[total++ % LOG_BUFFER_SIZE] = data[i];
    return Serial.write(data, size);
  }

  // Call once WiFi is up.
  void begin() {
#if defined(ESP8266)
    bootId = ESP.random();
#elif defined(ESP32)
    bootId = esp_random();
#endif
    server.on("/", [this]() { server.send_P(200, "text/html", LOG_PAGE); });
    server.on("/log", [this]() { sendLog(); });
    server.begin();
  }

  void handle() { server.handleClient(); }

 private:
  // Returns buffered text from byte offset ?from=N; X-Next is the offset to request next.
  void sendLog() {
    uint32_t end = total;
    uint32_t oldest = end > LOG_BUFFER_SIZE ? end - LOG_BUFFER_SIZE : 0;
    uint32_t from = strtoul(server.arg("from").c_str(), nullptr, 10);
    if (from < oldest || from > end) from = oldest;

    server.sendHeader("X-Boot", String(bootId));
    server.sendHeader("X-Next", String(end));
    server.sendHeader("Cache-Control", "no-store");
    server.setContentLength(end - from);
    server.send(200, "text/plain; charset=utf-8", "");

    // At most two chunks when the range wraps around the buffer.
    while (from < end) {
      size_t start = from % LOG_BUFFER_SIZE;
      size_t len = min<size_t>(end - from, LOG_BUFFER_SIZE - start);
      server.sendContent(buffer + start, len);
      from += len;
    }
  }

  LogWebServer server{80};
  char buffer[LOG_BUFFER_SIZE];
  uint32_t total = 0;
  uint32_t bootId = 0;
};

RemoteLog Log;
