# Remote Debugging

Read your board's serial monitor in a browser over Wi-Fi, including SinricPro SDK debug messages. Useful once the board is mounted somewhere a USB cable can't reach.

No extra libraries or cloud service: one header, [`RemoteLog.h`](RemoteLog.h), using the web server built into the ESP8266/ESP32 core. USB serial keeps working as usual.

## Run the example

**You need:** an ESP8266 or ESP32 board, the [SinricPro library](https://github.com/sinricpro/esp8266-esp32-sdk) (with ArduinoJson and WebSockets), and a Switch device in the [SinricPro portal](https://portal.sinric.pro).

1. Open `remote-debugging.ino` in the Arduino IDE.
2. Fill in `WIFI_SSID`, `WIFI_PASS`, `APP_KEY`, `APP_SECRET` and `SWITCH_ID`.
3. Select your board and upload over USB.
4. From a device on the same network, open `http://sinric-debug.local/`. If the name doesn't resolve, use the IP address printed on the serial monitor at 115200 baud.

Toggle the switch in the SinricPro app and the request appears on the page.

## Add it to your sketch

1. Copy `RemoteLog.h` next to your `.ino` file.
2. Point SinricPro's debug output at `Log`, and include the header **before** `SinricPro.h`:

   ```cpp
   #define ENABLE_DEBUG
   #define DEBUG_ESP_PORT Log
   #define NODEBUG_WEBSOCKETS
   #define NDEBUG

   #include "RemoteLog.h"
   #include "SinricPro.h"
   ```

3. After Wi-Fi connects, call `Log.begin();`
4. In `loop()`, call `Log.handle();`
5. Replace `Serial.print...` with `Log.print...` for anything you want to see remotely.

`Log.begin()` starts a web server on port 80, so it conflicts with a sketch that already uses that port.

## How it works

```mermaid
flowchart LR
    A[Your sketch] --> L[Log]
    B[SinricPro SDK] --> L
    L --> S[USB serial]
    L --> R[4 KB ring buffer in RAM]
    R --> W[Web server, port 80]
    W --> P[Browser page]
```

**1. One object, two destinations.** `RemoteLog` extends Arduino's `Print` class and implements `write()`. Each byte goes to `Serial` and into a buffer. Because `print`, `println` and `printf` all end up in `write()`, `Log` works wherever you'd use `Serial` for output.

**2. SDK messages come for free.** The SinricPro SDK prints its debug messages to whatever `DEBUG_ESP_PORT` names. The macro has to be defined, and `Log` declared, before `SinricPro.h` is included.

**3. A ring buffer keeps memory fixed.** The buffer holds the last 4096 bytes. `total` counts every byte ever written, and a byte lands at `total % LOG_BUFFER_SIZE`, overwriting the oldest one.

**4. The browser fetches only what's new.** The page polls once a second:

| Endpoint | Returns |
|---|---|
| `GET /` | The monitor page, stored in flash |
| `GET /log?from=N` | Plain text from byte offset `N` to the newest byte |

Each `/log` response carries two headers:

- `X-Next`: the offset to request next time.
- `X-Boot`: a random number chosen at startup. When it changes, the board has restarted, so the page starts again from offset 0 and marks the restart.

If `N` is older than what the buffer still holds, the board sends everything it has.

You can also read the log from a terminal:

```sh
curl http://sinric-debug.local/log
```

## Security

**The page has no password and uses plain HTTP.** Anyone on your network can read it.

With SinricPro debug output on, the log includes your **App Key**, device IDs, MAC address, IP address and request messages. Remove these before sharing a log in a bug report or screenshot.

Don't forward port 80 to the internet. For a finished product, remove `Log.begin()` or comment out `ENABLE_DEBUG`.

## Limitations

- The page only updates while `loop()` keeps running. Long `delay()` calls or blocking code stall it.
- Only the last 4 KB is kept, and a reboot clears it. Raise `LOG_BUFFER_SIZE` if you have RAM to spare. Heavy output can overwrite text before the page fetches it.
- Crash dumps, boot ROM messages and output from precompiled libraries show up only on USB serial.
- Messages logged before `Log.begin()` are buffered, but you can't view them until it runs. If Wi-Fi never connects, use USB.
- On ESP32, don't write to `Log` from several tasks at once; the buffer isn't locked.
- Output only: you can't send commands to the board from the page.
