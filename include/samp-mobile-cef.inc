// =============================================================================
// samp-mobile-cef.inc — Prestige Mobile CEF Plugin
// Pawn include untuk open.mp / SA-MP server
//
// Packet format dibaca dari:
//   Prestige_SAMPCLIENT/cef/SAMPMobileCef.h
//   Prestige_SAMPCLIENT/cef/SAMPMobileCef.cpp
//
// Plugin menyesuaikan client, bukan sebaliknya.
// =============================================================================

#if defined _INC_prestige_mobile_cef
    #endinput
#endif
#define _INC_prestige_mobile_cef

// -----------------------------------------------------------------------------
// RPC IDs — harus identik dengan enum CefRpcId di SAMPMobileCef.h
// -----------------------------------------------------------------------------
// Server→Client:
#define CEF_RPC_INIT_BROWSER         1
#define CEF_RPC_DESTROY_BROWSER      2
#define CEF_RPC_SHOW_BROWSER         3
#define CEF_RPC_HIDE_BROWSER         4
#define CEF_RPC_SET_BROWSER_URL      5
#define CEF_RPC_CHANGE_FOCUS         6
#define CEF_RPC_SERVER_EVENT         7
// Client→Server:
#define CEF_RPC_LIBRARY_INIT         8   // handshake: client mobile CEF siap
#define CEF_RPC_BROWSER_INIT         9   // browser selesai load
#define CEF_RPC_CLIENT_EVENT         10  // event dari HTML via cef.emit()

// Browser ID khusus: target semua browser milik player
#define MOBILE_CEF_BROWSER_ALL       (0xFFFF)

// Default packet ID (sama dengan g_nPacketId default di client = 252)
#define MOBILE_CEF_DEFAULT_PACKET_ID (252)

// -----------------------------------------------------------------------------
// Native Functions
// -----------------------------------------------------------------------------

// Buat browser baru dan muat URL
// Packet: u16 packetId | u32 RPC_InitBrowser | u16 browserId | u8 focused | u16 urlLen | url
native MobileCef_CreateBrowser(playerid, browserid, const url[], bool:focused = false);

// Tutup dan hapus browser
// Packet: u16 packetId | u32 RPC_DestroyBrowser | u16 browserId
native MobileCef_DestroyBrowser(playerid, browserid);

// Tampilkan browser
// Packet: u16 packetId | u32 RPC_ShowBrowser | u16 browserId
native MobileCef_ShowBrowser(playerid, browserid);

// Sembunyikan browser
// Packet: u16 packetId | u32 RPC_HideBrowser | u16 browserId
native MobileCef_HideBrowser(playerid, browserid);

// Ganti URL browser yang sudah ada
// Packet: u16 packetId | u32 RPC_SetBrowserUrl | u16 browserId | u16 urlLen | url
native MobileCef_SetBrowserUrl(playerid, browserid, const url[]);

// Set fokus browser (apakah HTML menerima sentuhan)
// Packet: u16 packetId | u32 RPC_ChangeBrowserFocus | u16 browserId | u8 focused
native MobileCef_FocusBrowser(playerid, browserid, bool:focused);

// Kirim event dari server ke HTML
// Packet: u16 packetId | u32 RPC_ServerEvent | u16 browserId | u16 nameLen | name | u16 dataLen | data
native MobileCef_EmitEvent(playerid, browserid, const eventName[], const eventData[] = "{}");

// Kirim event sederhana tanpa data
native MobileCef_EmitSimple(playerid, browserid, const eventName[]);

// Cek apakah player menggunakan mobile client (sudah kirim RPC_LibraryInit)
native bool:MobileCef_IsMobile(playerid);

// Reset state browser player
native MobileCef_ResetPlayer(playerid);

// -----------------------------------------------------------------------------
// Callbacks
// -----------------------------------------------------------------------------

// Dipanggil saat client mengirim RPC_LibraryInit (mobile CEF siap)
forward OnMobileCefConnect(playerid);

// Dipanggil saat player disconnect
forward OnMobileCefDisconnect(playerid);

// Dipanggil saat client mengirim RPC_BrowserInit (browser selesai load)
// success   : 1 jika berhasil, 0 jika gagal
// errorCode : -1 jika success, kode error jika gagal
forward OnMobileCefBrowserInit(playerid, browserid, bool:success, errorCode);

// Dipanggil saat client mengirim RPC_ClientEvent (HTML kirim event via cef.emit())
// eventName : nama event dari JS
// eventData : data JSON dari JS
forward OnMobileCefEvent(playerid, browserid, const eventName[], const eventData[]);
