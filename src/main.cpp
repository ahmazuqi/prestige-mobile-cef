/**
 * prestige-mobile-cef — open.mp / SA-MP Server Plugin
 *
 * Packet format dibaca langsung dari:
 *   Prestige_SAMPCLIENT/cef/SAMPMobileCef.cpp
 *   Prestige_SAMPCLIENT/cef/SAMPMobileCef.h
 *
 * Semua packet header: u16 packetId | u32 rpcId
 * Browser RPC lanjut dengan: u16 browserId
 *
 * RPC IDs (harus match dengan enum CefRpcId di client):
 *   Server→Client:
 *     RPC_InitBrowser       = 1
 *     RPC_DestroyBrowser    = 2
 *     RPC_ShowBrowser       = 3
 *     RPC_HideBrowser       = 4
 *     RPC_SetBrowserUrl     = 5
 *     RPC_ChangeBrowserFocus= 6
 *     RPC_ServerEvent       = 7
 *   Client→Server:
 *     RPC_LibraryInit       = 8  (handshake: client beritahu server bahwa mobile CEF siap)
 *     RPC_BrowserInit       = 9  (browser selesai load, kirim balik ke server)
 *     RPC_ClientEvent       = 10 (event dari HTML via cef.emit())
 *
 * Packet ID: dinamis, dikirim server ke client saat LibraryInit handshake.
 *            Default client = 252, bisa diatur via config.
 */

#include <sdk.hpp>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>
#include <cstdint>
#include <cstring>

// ─── RPC IDs (harus identik dengan CefRpcId di SAMPMobileCef.h) ──────────────
enum CefRpcId : uint32_t {
    RPC_InitBrowser        = 1,
    RPC_DestroyBrowser     = 2,
    RPC_ShowBrowser        = 3,
    RPC_HideBrowser        = 4,
    RPC_SetBrowserUrl      = 5,
    RPC_ChangeBrowserFocus = 6,
    RPC_ServerEvent        = 7,
    RPC_LibraryInit        = 8,
    RPC_BrowserInit        = 9,
    RPC_ClientEvent        = 10,
};

static constexpr uint16_t BROWSER_ALL = 0xFFFF;

// ─── Helper: write little-endian ─────────────────────────────────────────────
static void writeU8 (std::vector<uint8_t>& buf, uint8_t  v) { buf.push_back(v); }
static void writeU16(std::vector<uint8_t>& buf, uint16_t v) { buf.push_back(v & 0xFF); buf.push_back((v >> 8) & 0xFF); }
static void writeU32(std::vector<uint8_t>& buf, uint32_t v) { for (int i = 0; i < 4; i++) buf.push_back((v >> (8*i)) & 0xFF); }
static void writeStr(std::vector<uint8_t>& buf, const std::string& s) {
    writeU16(buf, static_cast<uint16_t>(s.size()));
    buf.insert(buf.end(), s.begin(), s.end());
}

// ─── Helper: build packet header ─────────────────────────────────────────────
static std::vector<uint8_t> makePacket(uint16_t packetId, CefRpcId rpcId) {
    std::vector<uint8_t> buf;
    writeU16(buf, packetId);
    writeU32(buf, static_cast<uint32_t>(rpcId));
    return buf;
}

// ─── Player state ─────────────────────────────────────────────────────────────
struct PlayerState {
    bool     isMobile  = false;
    uint16_t packetId  = 252; // default sama dengan client, server bisa override
};

// ─── Plugin ───────────────────────────────────────────────────────────────────
class PrestigeMobileCefPlugin final
    : public IPlugin
    , public PlayerConnectEventHandler
    , public PlayerDisconnectEventHandler
    , public PlayerPacketEventHandler
{
public:
    // ── Config ────────────────────────────────────────────────────────────────
    uint16_t defaultPacketId_ = 252; // sama dengan g_nPacketId default di client

    // ── IPlugin ──────────────────────────────────────────────────────────────

    StringView componentName() const override { return "prestige-mobile-cef"; }
    SemanticVersion componentVersion() const override { return { 1, 0, 0, 0 }; }

    void onLoad(ICore* c) override {
        core_ = c;
        core_->getPlayers().getPlayerConnectDispatcher().addEventHandler(this);
        core_->getPlayers().getPlayerDisconnectDispatcher().addEventHandler(this);
        core_->printLn("[prestige-mobile-cef] Plugin loaded v1.0.0");
        core_->printLn("[prestige-mobile-cef] Default Packet ID: %d", defaultPacketId_);
    }

    void onInit(IComponentList* components) override {}
    void onReady() override {}
    void onFree(IPlugin* component) override {}
    void free() override { delete this; }
    void reset() override {}

    // ── Player events ─────────────────────────────────────────────────────────

    void onPlayerConnect(IPlayer& player) override {
        players_[player.getID()] = PlayerState{};
    }

    void onPlayerDisconnect(IPlayer& player, PeerDisconnectReason reason) override {
        int id = player.getID();
        bool wasMobile = players_.count(id) && players_[id].isMobile;
        players_.erase(id);

        if (wasMobile) {
            triggerCallback("OnMobileCefDisconnect", [&](AMX* amx) {
                int idx;
                if (amx_FindPublic(amx, "OnMobileCefDisconnect", &idx) == AMX_ERR_NONE) {
                    amx_Push(amx, id);
                    amx_Exec(amx, nullptr, idx);
                }
            });
        }
    }

    // ── Packet handler (client → server) ──────────────────────────────────────
    // Header: u16 packetId | u32 rpcId | ...

    bool onPlayerPacket(IPlayer& player, NetworkBitStream& bs) override {
        int playerId = player.getID();

        // Baca packetId
        uint16_t packetId;
        if (!bs.readUINT16(packetId)) return false;

        // Cocokkan dengan packetId player (atau default jika belum init)
        uint16_t expectedId = players_.count(playerId) ? players_[playerId].packetId : defaultPacketId_;
        if (packetId != expectedId) return false;

        // Baca rpcId
        uint32_t rpcId;
        if (!bs.readUINT32(rpcId)) return false;

        switch (rpcId) {
            // ── RPC_LibraryInit (8): client beritahu server bahwa mobile CEF siap
            // Format: u16 packetId | u32 rpcId (tidak ada payload tambahan)
            case RPC_LibraryInit: {
                players_[playerId].isMobile  = true;
                players_[playerId].packetId  = packetId;
                core_->printLn("[prestige-mobile-cef] Player %d: mobile CEF ready (packetId=%d)", playerId, packetId);

                triggerCallback("OnMobileCefConnect", [&](AMX* amx) {
                    int idx;
                    if (amx_FindPublic(amx, "OnMobileCefConnect", &idx) == AMX_ERR_NONE) {
                        amx_Push(amx, playerId);
                        amx_Exec(amx, nullptr, idx);
                    }
                });
                return true;
            }

            // ── RPC_BrowserInit (9): browser selesai load
            // Format: u16 packetId | u32 rpcId | u16 browserId | u8 success | i16 errorCode
            case RPC_BrowserInit: {
                uint16_t browserId; uint8_t success; int16_t errorCode;
                if (!bs.readUINT16(browserId) || !bs.readUINT8(success)) return true;
                // errorCode: 2 bytes signed
                uint16_t errRaw; bs.readUINT16(errRaw);
                errorCode = static_cast<int16_t>(errRaw);

                triggerCallback("OnMobileCefBrowserInit", [&](AMX* amx) {
                    int idx;
                    if (amx_FindPublic(amx, "OnMobileCefBrowserInit", &idx) == AMX_ERR_NONE) {
                        amx_Push(amx, static_cast<cell>(errorCode));
                        amx_Push(amx, success ? 1 : 0);
                        amx_Push(amx, static_cast<cell>(browserId));
                        amx_Push(amx, playerId);
                        amx_Exec(amx, nullptr, idx);
                    }
                });
                return true;
            }

            // ── RPC_ClientEvent (10): event dari HTML via cef.emit()
            // Format: u16 packetId | u32 rpcId | u16 browserId | u16 nameLen | name | u16 dataLen | data
            case RPC_ClientEvent: {
                uint16_t browserId, nameLen, dataLen;
                if (!bs.readUINT16(browserId) || !bs.readUINT16(nameLen)) return true;

                std::string eventName(nameLen, '\0');
                if (!bs.readBytes(reinterpret_cast<uint8_t*>(eventName.data()), nameLen)) return true;

                if (!bs.readUINT16(dataLen)) return true;
                std::string eventData(dataLen, '\0');
                if (!bs.readBytes(reinterpret_cast<uint8_t*>(eventData.data()), dataLen)) return true;

                triggerCallback("OnMobileCefEvent", [&](AMX* amx) {
                    int idx;
                    if (amx_FindPublic(amx, "OnMobileCefEvent", &idx) == AMX_ERR_NONE) {
                        cell dataAddr, nameAddr;
                        amx_PushString(amx, &dataAddr, nullptr, eventData.c_str(), 0, 0);
                        amx_PushString(amx, &nameAddr, nullptr, eventName.c_str(), 0, 0);
                        amx_Push(amx, static_cast<cell>(browserId));
                        amx_Push(amx, playerId);
                        amx_Exec(amx, nullptr, idx);
                        amx_Release(amx, nameAddr);
                        amx_Release(amx, dataAddr);
                    }
                });
                return true;
            }
        }
        return false;
    }

    // ── Send helpers (server → client) ────────────────────────────────────────

    // RPC_InitBrowser (1): u16 packetId | u32 rpcId | u16 browserId | u8 focused | u16 urlLen | url
    void sendInitBrowser(int playerId, int browserId, const std::string& url, bool focused) {
        if (!isMobile(playerId)) return;
        IPlayer* p = core_->getPlayers().get(playerId);
        if (!p) return;

        uint16_t pid = players_[playerId].packetId;
        auto buf = makePacket(pid, RPC_InitBrowser);
        writeU16(buf, static_cast<uint16_t>(browserId));
        writeU8 (buf, focused ? 1 : 0);
        writeStr(buf, url);
        p->sendPacket(toBS(buf), 7, false);
    }

    // RPC_DestroyBrowser (2): u16 packetId | u32 rpcId | u16 browserId
    void sendDestroyBrowser(int playerId, int browserId) {
        sendSimple(playerId, RPC_DestroyBrowser, browserId);
    }

    // RPC_ShowBrowser (3)
    void sendShowBrowser(int playerId, int browserId) {
        sendSimple(playerId, RPC_ShowBrowser, browserId);
    }

    // RPC_HideBrowser (4)
    void sendHideBrowser(int playerId, int browserId) {
        sendSimple(playerId, RPC_HideBrowser, browserId);
    }

    // RPC_SetBrowserUrl (5): u16 packetId | u32 rpcId | u16 browserId | u16 urlLen | url
    void sendSetUrl(int playerId, int browserId, const std::string& url) {
        if (!isMobile(playerId)) return;
        IPlayer* p = core_->getPlayers().get(playerId);
        if (!p) return;

        uint16_t pid = players_[playerId].packetId;
        auto buf = makePacket(pid, RPC_SetBrowserUrl);
        writeU16(buf, static_cast<uint16_t>(browserId));
        writeStr(buf, url);
        p->sendPacket(toBS(buf), 7, false);
    }

    // RPC_ChangeBrowserFocus (6): u16 packetId | u32 rpcId | u16 browserId | u8 focused
    void sendSetFocus(int playerId, int browserId, bool focused) {
        if (!isMobile(playerId)) return;
        IPlayer* p = core_->getPlayers().get(playerId);
        if (!p) return;

        uint16_t pid = players_[playerId].packetId;
        auto buf = makePacket(pid, RPC_ChangeBrowserFocus);
        writeU16(buf, static_cast<uint16_t>(browserId));
        writeU8 (buf, focused ? 1 : 0);
        p->sendPacket(toBS(buf), 7, false);
    }

    // RPC_ServerEvent (7): u16 packetId | u32 rpcId | u16 browserId | u16 nameLen | name | u16 dataLen | data
    void sendServerEvent(int playerId, int browserId, const std::string& eventName, const std::string& eventData) {
        if (!isMobile(playerId)) return;
        IPlayer* p = core_->getPlayers().get(playerId);
        if (!p) return;

        uint16_t pid = players_[playerId].packetId;
        auto buf = makePacket(pid, RPC_ServerEvent);
        writeU16(buf, static_cast<uint16_t>(browserId));
        writeStr(buf, eventName);
        writeStr(buf, eventData);
        p->sendPacket(toBS(buf), 7, false);
    }

    bool isMobile(int playerId) {
        return players_.count(playerId) && players_[playerId].isMobile;
    }

    void resetPlayer(int playerId) {
        if (players_.count(playerId)) {
            players_[playerId].isMobile = false;
        }
    }

    // ── AMX management ────────────────────────────────────────────────────────

    void addAMX(AMX* amx) { amxList_[reinterpret_cast<uintptr_t>(amx)] = amx; }
    void removeAMX(AMX* amx) { amxList_.erase(reinterpret_cast<uintptr_t>(amx)); }

    static PrestigeMobileCefPlugin* Get() { return instance_; }
    static void SetInstance(PrestigeMobileCefPlugin* inst) { instance_ = inst; }

private:
    ICore* core_ = nullptr;
    std::unordered_map<int, PlayerState> players_;
    std::unordered_map<uintptr_t, AMX*> amxList_;
    static inline PrestigeMobileCefPlugin* instance_ = nullptr;

    // Kirim packet dengan hanya browserId (tanpa payload tambahan)
    void sendSimple(int playerId, CefRpcId rpcId, int browserId) {
        if (!isMobile(playerId)) return;
        IPlayer* p = core_->getPlayers().get(playerId);
        if (!p) return;

        uint16_t pid = players_[playerId].packetId;
        auto buf = makePacket(pid, rpcId);
        writeU16(buf, static_cast<uint16_t>(browserId));
        p->sendPacket(toBS(buf), 7, false);
    }

    // Convert vector ke NetworkBitStream
    NetworkBitStream toBS(const std::vector<uint8_t>& data) {
        NetworkBitStream bs;
        for (auto b : data) bs.writeUINT8(b);
        return bs;
    }

    // Trigger callback ke semua AMX yang terdaftar
    template<typename Fn>
    void triggerCallback(const char* name, Fn&& fn) {
        for (auto& [id, amx] : amxList_) fn(amx);
    }
};

// ─── AMX Natives ──────────────────────────────────────────────────────────────

static cell AMX_NATIVE_CALL n_MobileCef_CreateBrowser(AMX* amx, cell* params) {
    // MobileCef_CreateBrowser(playerid, browserid, url[], bool:focused)
    int playerid  = static_cast<int>(params[1]);
    int browserid = static_cast<int>(params[2]);
    char* url; amx_StrParam(amx, params[3], url);
    bool focused  = params[4] != 0;
    if (url) PrestigeMobileCefPlugin::Get()->sendInitBrowser(playerid, browserid, url, focused);
    return 1;
}

static cell AMX_NATIVE_CALL n_MobileCef_DestroyBrowser(AMX* amx, cell* params) {
    PrestigeMobileCefPlugin::Get()->sendDestroyBrowser(params[1], params[2]);
    return 1;
}

static cell AMX_NATIVE_CALL n_MobileCef_ShowBrowser(AMX* amx, cell* params) {
    PrestigeMobileCefPlugin::Get()->sendShowBrowser(params[1], params[2]);
    return 1;
}

static cell AMX_NATIVE_CALL n_MobileCef_HideBrowser(AMX* amx, cell* params) {
    PrestigeMobileCefPlugin::Get()->sendHideBrowser(params[1], params[2]);
    return 1;
}

static cell AMX_NATIVE_CALL n_MobileCef_SetBrowserUrl(AMX* amx, cell* params) {
    char* url; amx_StrParam(amx, params[3], url);
    if (url) PrestigeMobileCefPlugin::Get()->sendSetUrl(params[1], params[2], url);
    return 1;
}

static cell AMX_NATIVE_CALL n_MobileCef_FocusBrowser(AMX* amx, cell* params) {
    PrestigeMobileCefPlugin::Get()->sendSetFocus(params[1], params[2], params[3] != 0);
    return 1;
}

static cell AMX_NATIVE_CALL n_MobileCef_EmitEvent(AMX* amx, cell* params) {
    char* eventName; amx_StrParam(amx, params[3], eventName);
    char* eventData; amx_StrParam(amx, params[4], eventData);
    if (eventName && eventData)
        PrestigeMobileCefPlugin::Get()->sendServerEvent(params[1], params[2], eventName, eventData);
    return 1;
}

static cell AMX_NATIVE_CALL n_MobileCef_EmitSimple(AMX* amx, cell* params) {
    char* eventName; amx_StrParam(amx, params[3], eventName);
    if (eventName)
        PrestigeMobileCefPlugin::Get()->sendServerEvent(params[1], params[2], eventName, "{}");
    return 1;
}

static cell AMX_NATIVE_CALL n_MobileCef_IsMobile(AMX* amx, cell* params) {
    return PrestigeMobileCefPlugin::Get()->isMobile(params[1]) ? 1 : 0;
}

static cell AMX_NATIVE_CALL n_MobileCef_ResetPlayer(AMX* amx, cell* params) {
    PrestigeMobileCefPlugin::Get()->resetPlayer(params[1]);
    return 1;
}

static const AMX_NATIVE_INFO Natives[] = {
    { "MobileCef_CreateBrowser",  n_MobileCef_CreateBrowser  },
    { "MobileCef_DestroyBrowser", n_MobileCef_DestroyBrowser },
    { "MobileCef_ShowBrowser",    n_MobileCef_ShowBrowser    },
    { "MobileCef_HideBrowser",    n_MobileCef_HideBrowser    },
    { "MobileCef_SetBrowserUrl",  n_MobileCef_SetBrowserUrl  },
    { "MobileCef_FocusBrowser",   n_MobileCef_FocusBrowser   },
    { "MobileCef_EmitEvent",      n_MobileCef_EmitEvent      },
    { "MobileCef_EmitSimple",     n_MobileCef_EmitSimple     },
    { "MobileCef_IsMobile",       n_MobileCef_IsMobile       },
    { "MobileCef_ResetPlayer",    n_MobileCef_ResetPlayer    },
    { nullptr, nullptr }
};

// ─── open.mp entry point ──────────────────────────────────────────────────────

PLUGIN_EXPORT IPlugin* PLUGIN_CALL MakePlugin() {
    auto* plugin = new PrestigeMobileCefPlugin();
    PrestigeMobileCefPlugin::SetInstance(plugin);
    return plugin;
}
