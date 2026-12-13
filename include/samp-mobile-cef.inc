// =============================================================================
// samp-mobile-cef.inc — Prestige Mobile CEF Plugin
// Pawn include untuk plugin prestige-mobile-cef
// Dibuat untuk open.mp / SA-MP
// Menyesuaikan dengan Prestige SAMP Client (CefClientManager.java)
// =============================================================================

#if defined _INC_prestige_mobile_cef
    #endinput
#endif
#define _INC_prestige_mobile_cef

// -----------------------------------------------------------------------------
// Constants
// -----------------------------------------------------------------------------

// Target semua browser milik seorang player
#define MOBILE_CEF_BROWSER_ALL  (0xFFFF)

// Packet ID custom — harus sama dengan yang di-handle client C++
#define MOBILE_CEF_PACKET_ID    (222)

// -----------------------------------------------------------------------------
// Native Functions
// Semua fungsi ini mengirim packet ke client yang match dengan
// CefClientManager.java static methods
// -----------------------------------------------------------------------------

// Buat browser baru dan muat URL
// browserid : 0..32
// url       : https://... atau file:///android_asset/html/xxx.html
// focused   : true = HTML menerima sentuhan, false = sentuhan tembus ke game
native MobileCef_CreateBrowser(playerid, browserid, const url[], bool:focused = false);

// Tutup dan hapus browser
native MobileCef_DestroyBrowser(playerid, browserid);

// Tampilkan browser yang sudah dibuat
native MobileCef_ShowBrowser(playerid, browserid);

// Sembunyikan browser
native MobileCef_HideBrowser(playerid, browserid);

// Ganti URL browser yang sudah ada
native MobileCef_SetBrowserUrl(playerid, browserid, const url[]);

// Set fokus browser (apakah HTML menerima sentuhan)
native MobileCef_FocusBrowser(playerid, browserid, bool:focused);

// Kirim event dari server ke HTML di client
// eventName : nama event string
// eventData : data JSON string
native MobileCef_EmitEvent(playerid, browserid, const eventName[], const eventData[] = "{}");

// Kirim event sederhana tanpa data JSON
native MobileCef_EmitSimple(playerid, browserid, const eventName[]);

// Cek apakah player menggunakan mobile client
native bool:MobileCef_IsMobile(playerid);

// Reset semua browser player (dipanggil saat disconnect)
native MobileCef_ResetPlayer(playerid);

// -----------------------------------------------------------------------------
// Callbacks
// Dipanggil oleh plugin ke gamemode/filterscript
// Harus match dengan nativeOnBrowserInit dan nativeSendClientEvent di client
// -----------------------------------------------------------------------------

// Dipanggil saat browser selesai load halaman
// success   : true jika berhasil
// errorCode : -1 jika success, kode error jika gagal
forward OnMobileCefBrowserInit(playerid, browserid, bool:success, errorCode);

// Dipanggil saat client disconnect — cleanup semua browser
forward OnMobileCefConnect(playerid);
forward OnMobileCefDisconnect(playerid);

// Dipanggil saat HTML kirim event via cef.emit(name, data)
// eventName : nama event dari JS
// eventData : data JSON dari JS
forward OnMobileCefEvent(playerid, browserid, const eventName[], const eventData[]);
