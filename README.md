# prestige-mobile-cef

open.mp / SA-MP plugin untuk kontrol WebView di **Prestige SAMP Client**.

Plugin ini **menyesuaikan dengan client** — format packet, callback, dan native function disesuaikan dengan implementasi di `CefClientManager.java` dan `CefJavaManager.java` pada Prestige SAMP Client.

---

## Instalasi

1. Copy `prestige-mobile-cef.so` (Linux) atau `prestige-mobile-cef.dll` (Windows) ke folder `plugins/`
2. Copy `samp-mobile-cef.inc` ke folder `pawno/include/`
3. Tambahkan ke `config.json`:
```json
{
  "pawn": {
    "legacy_plugins": ["prestige-mobile-cef"]
  }
}
```

---

## Penggunaan di Pawn

```pawn
#include <samp-mobile-cef>

public OnPlayerSpawn(playerid) {
    if (MobileCef_IsMobile(playerid)) {
        // Buka halaman web
        MobileCef_CreateBrowser(playerid, 0, "https://example.com/hud.html", false);
    }
    return 1;
}

// Dipanggil saat browser selesai load
public OnMobileCefBrowserInit(playerid, browserid, bool:success, errorCode) {
    if (success) {
        // Kirim data ke HTML
        new data[128];
        format(data, sizeof(data), "{\"name\":\"%s\"}", "Player");
        MobileCef_EmitEvent(playerid, browserid, "onInit", data);
    }
    return 1;
}

// Dipanggil saat HTML kirim event via cef.emit()
public OnMobileCefEvent(playerid, browserid, const eventName[], const eventData[]) {
    if (!strcmp(eventName, "btnPlay")) {
        SpawnPlayer(playerid);
    }
    return 1;
}

public OnMobileCefDisconnect(playerid) {
    // Cleanup otomatis saat player disconnect
    return 1;
}
```

---

## HTML Side

```javascript
// Terima event dari server
window.addEventListener("onInit", function(e) {
    const data = JSON.parse(e.detail);
    console.log("Player name:", data.name);
});

// Kirim event ke server
document.getElementById("btnPlay").onclick = function() {
    cef.emit("btnPlay", "");
};
```

---

## Packet Format

| Direction | Packet ID | Description |
|-----------|-----------|-------------|
| Server→Client | 222 | Semua perintah browser |
| Client→Server | 222 | Browser init, event dari HTML |

---

## Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

---

## Kompatibilitas

- **open.mp** 1.x
- **Prestige SAMP Client** v21.0+
- Android 7.0+ (API 24+)
