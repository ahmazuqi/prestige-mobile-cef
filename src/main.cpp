/**
 * prestige-mobile-cef — open.mp / SA-MP Plugin
 *
 * Plugin ini menyesuaikan dengan Prestige SAMP Client:
 *   - CefClientManager.java (static methods dipanggil dari JNI)
 *   - CefJavaManager.java   (openBrowser, dispatchServerEvent, dll)
 *
 * Packet format match dengan yang di-handle native C++ client
 * (Prestige_SAMPCLIENT/cef/SAMPMobileCef.cpp)
 */

#include <sdk.hpp>
#include <Server/Components/CustomModels/custommodels.hpp>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>
#include <cstdint>

// ─── Packet IDs ──────────────────────────────────────────────────────────────
// Harus match dengan MOBILE_CEF_PACKET_ID di client C++
static constexpr uint8_t PACKET_ID = 222;

// ─── Packet Types (server → client) ──────────────────────────────────────────
enum PacketType : uint8_t {
    PACKET_CREATE_BROWSER   = 1,  // openBrowser
    PACKET_DESTROY_BROWSER  = 2,  // destroyBrowser
    PACKET_SHOW_BROWSER     = 3,  // showBrowser
    PACKET_HIDE_BROWSER     = 4,  // hideBrowser
    PACKET_SET_URL          = 5,  // loadUrl
    PACKET_EMIT_EVENT       = 6,  // dispatchServerEvent
    PACKET_SET_FOCUS        = 7,  // setBrowserFocus
};

// ─── Packet Types (client → server) ──────────────────────────────────────────
enum ClientPacketType : uint8_t {
    CPACKET_BROWSER_INIT    = 1,  // nativeOnBrowserInit
    CPACKET_CLIENT_EVENT    = 2,  // nativeSendClientEvent
    CPACKET_CONNECT         = 3,  // player connect dengan mobile client
};

// ─── Player state ─────────────────────────────────────────────────────────────
struct PlayerState {
    bool isMobile = false;
    std::unordered_map<int, bool> browsers; // browserid -> isOpen
};

// ─── Plugin class ─────────────────────────────────────────────────────────────
class PrestigeMobileCefPlugin final
    : public IPlugin
    , public PlayerConnectEventHandler
    , public PlayerDisconnectEventHandler
    , public PlayerPacketEventHandler
{
public:
    // ── IPlugin ──────────────────────────────────────────────────────────────

    StringView componentName() const override { return "prestige-mobile-cef"; }
    SemanticVersion componentVersion() const override { return { 1, 0, 0, 0 }; }

    void onLoad(ICore* c) override {
        core_ = c;
        core_->getPlayers().getPlayerConnectDispatcher().addEventHandler(this);
        core_->getPlayers().getPlayerDisconnectDispatcher().addEventHandler(this);
        core_->printLn("[prestige-mobile-cef] Plugin loaded v1.0.0");
        core_->printLn("[prestige-mobile-cef] Packet ID: %d", PACKET_ID);
    }

    void onInit(IComponentList* components) override {}

    void onReady() override {
        // Register AMX natives saat semua komponen siap
    }

    void onFree(IPlugin* component) override {}

    void free() override { delete this; }

    void reset() override {}

    // ── Player events ─────────────────────────────────────────────────────────

    void onPlayerConnect(IPlayer& player) override {
        int id = player.getID();
        players_[id] = PlayerState{};
    }

    void onPlayerDisconnect(IPlayer& player, PeerDisconnectReason reason) override {
        int id = player.getID();
        bool isMobile = false;
        if (players_.count(id)) {
            isMobile = players_[id].isMobile;
            players_.erase(id);
        }

        if (isMobile) {
            // Trigger OnMobileCefDisconnect di Pawn
            for (auto& [scriptId, amx] : amxList_) {
                int idx;
                if (amx_FindPublic(amx, "OnMobileCefDisconnect", &idx) == AMX_ERR_NONE) {
                    amx_Push(amx, id);
                    amx_Exec(amx, nullptr, idx);
                }
            }
        }
    }

    // ── Packet handler (client → server) ──────────────────────────────────────

    bool onPlayerPacket(IPlayer& player, NetworkBitStream& bs) override {
        uint8_t packetId;
        if (!bs.readUINT8(packetId) || packetId != PACKET_ID) return false;

        uint8_t type;
        if (!bs.readUINT8(type)) return false;

        int playerId = player.getID();

        switch (static_cast<ClientPacketType>(type)) {
            case CPACKET_CONNECT: {
                // Player connect dengan mobile client
                players_[playerId].isMobile = true;
                core_->printLn("[prestige-mobile-cef] Player %d connected with mobile client", playerId);

                // Trigger OnMobileCefConnect
                for (auto& [scriptId, amx] : amxList_) {
                    int idx;
                    if (amx_FindPublic(amx, "OnMobileCefConnect", &idx) == AMX_ERR_NONE) {
                        amx_Push(amx, playerId);
                        amx_Exec(amx, nullptr, idx);
                    }
                }
                return true;
            }

            case CPACKET_BROWSER_INIT: {
                // nativeOnBrowserInit(browserId, isSuccess, errorCode)
                int32_t browserId;
                uint8_t isSuccess;
                int32_t errorCode;
                if (!bs.readINT32(browserId)) return true;
                if (!bs.readUINT8(isSuccess)) return true;
                if (!bs.readINT32(errorCode)) return true;

                // Trigger OnMobileCefBrowserInit
                for (auto& [scriptId, amx] : amxList_) {
                    int idx;
                    if (amx_FindPublic(amx, "OnMobileCefBrowserInit", &idx) == AMX_ERR_NONE) {
                        amx_Push(amx, errorCode);
                        amx_Push(amx, isSuccess ? 1 : 0);
                        amx_Push(amx, browserId);
                        amx_Push(amx, playerId);
                        amx_Exec(amx, nullptr, idx);
                    }
                }
                return true;
            }

            case CPACKET_CLIENT_EVENT: {
                // nativeSendClientEvent(browserId, eventName, eventDataJson)
                int32_t browserId;
                if (!bs.readINT32(browserId)) return true;

                // Read event name
                uint16_t nameLen;
                if (!bs.readUINT16(nameLen) || nameLen > 256) return true;
                std::string eventName(nameLen, '\0');
                if (!bs.readBytes(reinterpret_cast<uint8_t*>(eventName.data()), nameLen)) return true;

                // Read event data
                uint16_t dataLen;
                if (!bs.readUINT16(dataLen) || dataLen > 4096) return true;
                std::string eventData(dataLen, '\0');
                if (!bs.readBytes(reinterpret_cast<uint8_t*>(eventData.data()), dataLen)) return true;

                // Trigger OnMobileCefEvent
                for (auto& [scriptId, amx] : amxList_) {
                    int idx;
                    if (amx_FindPublic(amx, "OnMobileCefEvent", &idx) == AMX_ERR_NONE) {
                        // Push strings (Pawn: last param pushed first)
                        cell dataAddr, nameAddr;
                        amx_PushString(amx, &dataAddr, nullptr, eventData.c_str(), 0, 0);
                        amx_PushString(amx, &nameAddr, nullptr, eventName.c_str(), 0, 0);
                        amx_Push(amx, browserId);
                        amx_Push(amx, playerId);
                        amx_Exec(amx, nullptr, idx);
                        amx_Release(amx, nameAddr);
                        amx_Release(amx, dataAddr);
                    }
                }
                return true;
            }
        }
        return false;
    }

    // ── Send helpers (server → client) ────────────────────────────────────────

    void sendCreateBrowser(int playerId, int browserId, const std::string& url, bool focused) {
        if (!players_.count(playerId) || !players_[playerId].isMobile) return;
        IPlayer* player = core_->getPlayers().get(playerId);
        if (!player) return;

        NetworkBitStream bs;
        bs.writeUINT8(PACKET_ID);
        bs.writeUINT8(PACKET_CREATE_BROWSER);
        bs.writeINT32(browserId);
        bs.writeUINT8(focused ? 1 : 0);
        bs.writeUINT16(static_cast<uint16_t>(url.size()));
        bs.writeBytes(reinterpret_cast<const uint8_t*>(url.data()), url.size());
        player->sendPacket(bs, 7, false);
        players_[playerId].browsers[browserId] = true;
    }

    void sendDestroyBrowser(int playerId, int browserId) {
        IPlayer* player = core_->getPlayers().get(playerId);
        if (!player) return;
        NetworkBitStream bs;
        bs.writeUINT8(PACKET_ID);
        bs.writeUINT8(PACKET_DESTROY_BROWSER);
        bs.writeINT32(browserId);
        player->sendPacket(bs, 7, false);
        if (players_.count(playerId)) players_[playerId].browsers.erase(browserId);
    }

    void sendShowBrowser(int playerId, int browserId) {
        IPlayer* player = core_->getPlayers().get(playerId);
        if (!player) return;
        NetworkBitStream bs;
        bs.writeUINT8(PACKET_ID);
        bs.writeUINT8(PACKET_SHOW_BROWSER);
        bs.writeINT32(browserId);
        player->sendPacket(bs, 7, false);
    }

    void sendHideBrowser(int playerId, int browserId) {
        IPlayer* player = core_->getPlayers().get(playerId);
        if (!player) return;
        NetworkBitStream bs;
        bs.writeUINT8(PACKET_ID);
        bs.writeUINT8(PACKET_HIDE_BROWSER);
        bs.writeINT32(browserId);
        player->sendPacket(bs, 7, false);
    }

    void sendSetUrl(int playerId, int browserId, const std::string& url) {
        IPlayer* player = core_->getPlayers().get(playerId);
        if (!player) return;
        NetworkBitStream bs;
        bs.writeUINT8(PACKET_ID);
        bs.writeUINT8(PACKET_SET_URL);
        bs.writeINT32(browserId);
        bs.writeUINT16(static_cast<uint16_t>(url.size()));
        bs.writeBytes(reinterpret_cast<const uint8_t*>(url.data()), url.size());
        player->sendPacket(bs, 7, false);
    }

    void sendEmitEvent(int playerId, int browserId, const std::string& eventName, const std::string& eventData) {
        IPlayer* player = core_->getPlayers().get(playerId);
        if (!player) return;
        NetworkBitStream bs;
        bs.writeUINT8(PACKET_ID);
        bs.writeUINT8(PACKET_EMIT_EVENT);
        bs.writeINT32(browserId);
        bs.writeUINT16(static_cast<uint16_t>(eventName.size()));
        bs.writeBytes(reinterpret_cast<const uint8_t*>(eventName.data()), eventName.size());
        bs.writeUINT16(static_cast<uint16_t>(eventData.size()));
        bs.writeBytes(reinterpret_cast<const uint8_t*>(eventData.data()), eventData.size());
        player->sendPacket(bs, 7, false);
    }

    void sendSetFocus(int playerId, int browserId, bool focused) {
        IPlayer* player = core_->getPlayers().get(playerId);
        if (!player) return;
        NetworkBitStream bs;
        bs.writeUINT8(PACKET_ID);
        bs.writeUINT8(PACKET_SET_FOCUS);
        bs.writeINT32(browserId);
        bs.writeUINT8(focused ? 1 : 0);
        player->sendPacket(bs, 7, false);
    }

    bool isMobile(int playerId) {
        return players_.count(playerId) && players_[playerId].isMobile;
    }

    void resetPlayer(int playerId) {
        if (players_.count(playerId)) {
            players_[playerId].browsers.clear();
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
};

// ─── AMX Native implementations ───────────────────────────────────────────────

static cell AMX_NATIVE_CALL n_MobileCef_CreateBrowser(AMX* amx, cell* params) {
    // params: playerid, browserid, url[], focused
    int playerid = static_cast<int>(params[1]);
    int browserid = static_cast<int>(params[2]);
    char* url; amx_StrParam(amx, params[3], url);
    bool focused = params[4] != 0;
    if (url) PrestigeMobileCefPlugin::Get()->sendCreateBrowser(playerid, browserid, url, focused);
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
        PrestigeMobileCefPlugin::Get()->sendEmitEvent(params[1], params[2], eventName, eventData);
    return 1;
}

static cell AMX_NATIVE_CALL n_MobileCef_EmitSimple(AMX* amx, cell* params) {
    char* eventName; amx_StrParam(amx, params[3], eventName);
    if (eventName)
        PrestigeMobileCefPlugin::Get()->sendEmitEvent(params[1], params[2], eventName, "{}");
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
