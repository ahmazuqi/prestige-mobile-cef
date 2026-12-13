# prestige-mobile-cef

open.mp **component** untuk kontrol WebView (CEF) di **Prestige SAMP Client**.

Packet format match 1:1 dengan `Prestige_SAMPCLIENT/cef/SAMPMobileCef.cpp`.

---

## Instalasi

1. Copy `prestige-mobile-cef.so` (Linux) atau `prestige-mobile-cef.dll` (Windows) ke folder `components/`
2. Copy `samp-mobile-cef.inc` ke folder `pawno/include/`
3. Tambahkan ke `config.json`:
```json
{
  "components": ["samp-mobile-cef", "prestige-mobile-cef"]
}
```

> **Bukan** `legacy_plugins` — ini open.mp component.

---

## Penggunaan di Pawn

```pawn
#include <samp-mobile-cef>

public OnMobileCefConnect(playerid) {
    // Player mobile terdeteksi, buka HUD
    MobileCef_CreateBrowser(playerid, 0, "file:///android_asset/html/speedo.html", false);
    return 1;
}

public OnMobileCefBrowserInit(playerid, browserid, bool:success, errorCode) {
    if (success && browserid == 0) {
        // HUD siap, kirim data pertama
        new data[64];
        format(data, sizeof(data), "{\"hp\":100,\"armor\":0}");
        MobileCef_EmitEvent(playerid, 0, "updateHUD", data);
    }
    return 1;
}

public OnMobileCefEvent(playerid, browserid, const eventName[], const eventData[]) {
    if (!strcmp(eventName, "btnPlay")) {
        SpawnPlayer(playerid);
    }
    return 1;
}

public OnMobileCefDisconnect(playerid) {
    return 1;
}
```

---

## Packet Format

Semua packet: `u16 packetId | u32 rpcId | u16 browserId | ...`

| RPC | ID | Arah | Payload |
|---|---|---|---|
| InitBrowser | 1 | S→C | browserId, focused, urlLen, url |
| DestroyBrowser | 2 | S→C | browserId |
| ShowBrowser | 3 | S→C | browserId |
| HideBrowser | 4 | S→C | browserId |
| SetBrowserUrl | 5 | S→C | browserId, urlLen, url |
| ChangeBrowserFocus | 6 | S→C | browserId, focused |
| ServerEvent | 7 | S→C | browserId, nameLen, name, dataLen, data |
| LibraryInit | 8 | C→S | *(handshake, no payload)* |
| BrowserInit | 9 | C→S | browserId, success, errorCode |
| ClientEvent | 10 | C→S | browserId, nameLen, name, dataLen, data |

---

## Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
