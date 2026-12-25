/*
 * SPDX-License-Identifier: MIT
 */
#include "app_wifitest.h"
#include "oui_table.h"
#include <icon_wifitest.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <apps/common/audio/audio.h>
#include <esp_wifi.h>
#include <esp_netif.h>
#include <esp_netif_ip_addr.h>
#include <esp_netif_net_stack.h>
#include <lwip/sockets.h>
#include <lwip/etharp.h>
#include <lwip/netif.h>
#include <lwip/ip_addr.h>
#include <lwip/tcpip.h>
#include <lwip/priv/tcpip_priv.h>
#include <ping/ping_sock.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace mooncake;

namespace {

constexpr const char* kTag = "WiFiTest";

esp_netif_t* sta_netif()
{
    return esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
}

bool ip_to_str(const ip4_addr_t* ip, char* out, size_t n)
{
    if (!ip) return false;
    const uint32_t a = ip4_addr_get_u32(ip);
    std::snprintf(out, n, "%u.%u.%u.%u", unsigned(a & 0xff), unsigned((a >> 8) & 0xff),
                  unsigned((a >> 16) & 0xff), unsigned((a >> 24) & 0xff));
    return true;
}

bool ip_to_str_u32(uint32_t a, char* out, size_t n)
{
    std::snprintf(out, n, "%u.%u.%u.%u", unsigned(a & 0xff), unsigned((a >> 8) & 0xff),
                  unsigned((a >> 16) & 0xff), unsigned((a >> 24) & 0xff));
    return true;
}

// ---------------- ping ----------------
struct PingCtx {
    uint32_t min_ms = 0xffffffffu;
    uint32_t max_ms = 0;
    uint32_t sum_ms = 0;
    int recv        = 0;
    int sent        = 0;
    volatile bool done = false;
};

void ping_success_cb(esp_ping_handle_t hdl, void* args)
{
    auto* c = static_cast<PingCtx*>(args);
    uint32_t gap = 0;
    esp_ping_get_profile(hdl, ESP_PING_PROF_TIMEGAP, &gap, sizeof(gap));
    if (gap < c->min_ms) c->min_ms = gap;
    if (gap > c->max_ms) c->max_ms = gap;
    c->sum_ms += gap;
    c->recv++;
}

void ping_timeout_cb(esp_ping_handle_t, void*) {}

void ping_end_cb(esp_ping_handle_t, void* args)
{
    static_cast<PingCtx*>(args)->done = true;
}

bool do_ping(const char* target, PingCtx& ctx, int count = 4)
{
    ctx = PingCtx{};
    ip_addr_t addr;
    if (!ipaddr_aton(target, &addr)) return false;
    esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
    cfg.count             = count;
    cfg.interval_ms       = 220;
    cfg.timeout_ms        = 600;
    cfg.data_size         = 16;
    cfg.target_addr       = addr;
    esp_ping_callbacks_t cbs = {};
    cbs.cb_args          = &ctx;
    cbs.on_ping_success  = ping_success_cb;
    cbs.on_ping_timeout  = ping_timeout_cb;
    cbs.on_ping_end      = ping_end_cb;
    esp_ping_handle_t hdl = nullptr;
    if (esp_ping_new_session(&cfg, &cbs, &hdl) != ESP_OK) {
        return false;
    }
    ctx.sent = count;
    esp_ping_start(hdl);
    const uint32_t t0 = GetHAL().millis();
    while (!ctx.done && GetHAL().millis() - t0 < uint32_t(count) * 900 + 1000) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    esp_ping_stop(hdl);
    esp_ping_delete_session(hdl);
    return ctx.recv > 0;
}

const char* auth_name(wifi_auth_mode_t m)
{
    switch (m) {
        case WIFI_AUTH_OPEN: return "OPEN";
        case WIFI_AUTH_WEP: return "WEP";
        case WIFI_AUTH_WPA_PSK: return "WPA";
        case WIFI_AUTH_WPA2_PSK: return "WPA2";
        case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/2";
        case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2E";
        case WIFI_AUTH_WPA3_PSK: return "WPA3";
        case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/3";
        case WIFI_AUTH_OWE: return "OWE";
        default: return "WPA";
    }
}

const char* kind_label(uint8_t kind)
{
    switch (kind) {
        case view::kLanRouter: return "ROUTER";
        case view::kLanPc: return "PC";
        case view::kLanPhone: return "PHONE";
        case view::kLanCamera: return "CAM";
        case view::kLanTv: return "TV";
        case view::kLanPrinter: return "PRINT";
        case view::kLanIot: return "IOT";
        case view::kLanWatch: return "WATCH";
        case view::kLanSpeaker: return "SPEAKER";
        case view::kLanNas: return "NAS";
        case view::kLanConsole: return "GAME";
        default: return "DEVICE";
    }
}

void classify_lan(const uint8_t mac[6], uint32_t ip, uint32_t gw, uint32_t self,
                  view::LanRow& row)
{
    row.kind = view::kLanUnknown;
    if (ip == self) {
        row.kind = view::kLanWatch;
    } else if (ip == gw) {
        row.kind = view::kLanRouter;
    } else {
        const uint32_t prefix = (uint32_t(mac[0]) << 16) | (uint32_t(mac[1]) << 8) | mac[2];
        const uint8_t kind = lookup_oui(prefix);
        if (kind != 0) {
            row.kind = kind;
        } else if (mac[0] & 0x02) {
            // Locally administered (random) MAC: usually a modern phone.
            row.kind = view::kLanPhone;
            std::snprintf(row.kind_name, sizeof(row.kind_name), "%s", "MOBILE");
            return;
        }
    }
    std::snprintf(row.kind_name, sizeof(row.kind_name), "%s", kind_label(row.kind));
}

struct ArpReqCall {
    struct tcpip_api_call_data call;
    struct netif* netif;
    ip4_addr_t ip;
};

volatile int s_last_arp_err = 999;

err_t arp_req_call(struct tcpip_api_call_data* call)
{
    auto* c = reinterpret_cast<ArpReqCall*>(call);
    s_last_arp_err = int(etharp_request(c->netif, &c->ip));
    return ERR_OK;
}

}  // namespace

AppWifiTest::AppWifiTest()
{
    setAppInfo().name = "Wi-Fi Test";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_wifitest);
}

void AppWifiTest::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppWifiTest::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");
    _key_manager = std::make_unique<input::KeyManager>();
    _view        = std::make_unique<view::WifiTestView>();
    _scene       = view::WifiScene{};
    _scene.page  = view::kPageScan;
    _last_poll   = 0;
    _last_render = 0;
    _auto_scanned = false;
    _wifi_was_off = false;

    if (!GetHAL().isWifiEnabled(true)) {
        mclog::tagInfo(kTag, "Wi-Fi disabled -> enabling");
        GetHAL().setWifiEnabled(true, false);
        _wifi_was_off = true;
    }
    refresh_link();
    mclog::tagInfo(kTag, "wifi enabled={} connected={}", GetHAL().isWifiEnabled(), _scene.connected);
}

void AppWifiTest::refresh_link()
{
    const auto st = GetHAL().getWifiStatus();
    _scene.connected = st.connected;
    if (st.connected) {
        wifi_ap_record_t ap = {};
        if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
            std::strncpy(_scene.link_ssid, reinterpret_cast<const char*>(ap.ssid),
                         sizeof(_scene.link_ssid) - 1);
            _scene.link_rssi = ap.rssi;
            _scene.link_ch   = ap.primary;
        } else {
            std::strncpy(_scene.link_ssid, st.ssid.c_str(), sizeof(_scene.link_ssid) - 1);
        }
        esp_netif_t* nif = sta_netif();
        if (nif) {
            esp_netif_ip_info_t ipi = {};
            if (esp_netif_get_ip_info(nif, &ipi) == ESP_OK && ipi.ip.addr != 0) {
                char b[16];
                ip_to_str_u32(ipi.ip.addr, b, sizeof(b));
                std::snprintf(_scene.ip, sizeof(_scene.ip), "%s", b);
                ip_to_str_u32(ipi.gw.addr, b, sizeof(b));
                std::snprintf(_scene.gw, sizeof(_scene.gw), "%s", b);
                _scene.have_info = true;
            }
            esp_netif_dns_info_t dns = {};
            if (esp_netif_get_dns_info(nif, ESP_NETIF_DNS_MAIN, &dns) == ESP_OK &&
                dns.ip.type == ESP_IPADDR_TYPE_V4 && dns.ip.u_addr.ip4.addr != 0) {
                char b[16];
                ip_to_str_u32(dns.ip.u_addr.ip4.addr, b, sizeof(b));
                std::snprintf(_scene.dns, sizeof(_scene.dns), "%s", b);
            }
        }
    } else {
        std::strncpy(_scene.link_ssid, "not connected", sizeof(_scene.link_ssid) - 1);
        std::snprintf(_scene.ip, sizeof(_scene.ip), "--");
        std::snprintf(_scene.gw, sizeof(_scene.gw), "--");
        std::snprintf(_scene.dns, sizeof(_scene.dns), "--");
    }
}

bool AppWifiTest::ensure_connected()
{
    const auto st = GetHAL().getWifiStatus();
    if (st.connected) return true;
    if (!GetHAL().isWifiEnabled(true)) {
        GetHAL().setWifiEnabled(true, false);
    }
    return false;
}

void AppWifiTest::render_now()
{
    if (_view) {
        _last_render = GetHAL().millis();
        _view->update(_scene);
    }
}

void AppWifiTest::run_scan()
{
    if (!ensure_connected()) {
        std::snprintf(_scene.scan_note, sizeof(_scene.scan_note), "connect Wi-Fi first");
        _scene.ap_count = 0;
        return;
    }
    mclog::tagInfo(kTag, "run_scan");
    _scene.busy = true;
    std::snprintf(_scene.scan_note, sizeof(_scene.scan_note), "scanning...");
    render_now();

    wifi_scan_config_t cfg = {};
    cfg.scan_type          = WIFI_SCAN_TYPE_ACTIVE;
    cfg.scan_time.active.min = 20;
    cfg.scan_time.active.max = 80;
    esp_err_t err = esp_wifi_scan_start(&cfg, true);
    uint16_t num = 0;
    mclog::tagInfo(kTag, "scan_start err={}", int(err));
    if (err == ESP_OK) {
        esp_wifi_scan_get_ap_num(&num);
        static wifi_ap_record_t recs[48] = {};
        // Fixed capacity: on this IDF get_ap_num can report 0 while results exist.
        uint16_t want = 48;
        esp_err_t rerr = esp_wifi_scan_get_ap_records(&want, recs);
        mclog::tagInfo(kTag, "scan num={} records={} rerr={}", int(num), int(want), int(rerr));
        if (rerr == ESP_OK) {
            std::sort(recs, recs + want,
                      [](const wifi_ap_record_t& a, const wifi_ap_record_t& b) {
                          return a.rssi > b.rssi;
                      });
            std::memset(_scene.ch_count, 0, sizeof(_scene.ch_count));
            for (int i = 0; i < int(want); ++i) {
                const uint8_t ch = recs[i].primary;
                if (ch >= 1 && ch <= 13) ++_scene.ch_count[ch];
            }
            _scene.ap_count = std::min<int>(want, 48);
            for (int i = 0; i < _scene.ap_count; ++i) {
                auto& row = _scene.aps[i];
                std::memset(&row, 0, sizeof(row));
                if (recs[i].ssid[0] == 0) {
                    std::snprintf(row.ssid, sizeof(row.ssid), "(hidden)");
                } else {
                    std::snprintf(row.ssid, sizeof(row.ssid), "%.19s",
                                  reinterpret_cast<const char*>(recs[i].ssid));
                }
                row.rssi = recs[i].rssi;
                row.ch   = recs[i].primary;
                std::snprintf(row.sec, sizeof(row.sec), "%s", auth_name(recs[i].authmode));
                std::snprintf(row.bssid, sizeof(row.bssid), "%02X:%02X:%02X:%02X:%02X:%02X",
                              recs[i].bssid[0], recs[i].bssid[1], recs[i].bssid[2],
                              recs[i].bssid[3], recs[i].bssid[4], recs[i].bssid[5]);
            }
            _scene.sel = _scene.ap_count > 0 ? 0 : -1;
            _scene.radar_sel = -1;
            _scene.radar_sel_lan = -1;
        }
    } else {
        std::snprintf(_scene.scan_note, sizeof(_scene.scan_note), "scan failed (%d)", int(err));
        mclog::tagWarn(kTag, "scan err {}", int(err));
    }
    if (_scene.ap_count == 0 && err == ESP_OK) {
        std::snprintf(_scene.scan_note, sizeof(_scene.scan_note), "scan ok: 0 APs");
    }
    _scene.busy = false;
    mclog::tagInfo(kTag, "scan done ap_count={}", _scene.ap_count);
    render_now();
}

void AppWifiTest::run_ping()
{
    if (!ensure_connected()) {
        std::snprintf(_scene.ping_gw, sizeof(_scene.ping_gw), "connect Wi-Fi first");
        _scene.ping_net[0] = '\0';
        return;
    }
    refresh_link();
    _scene.busy = true;
    std::snprintf(_scene.ping_gw, sizeof(_scene.ping_gw), "pinging...");
    _scene.ping_net[0] = '\0';
    render_now();

    char gw[20] = "192.168.1.1";
    if (std::strcmp(_scene.gw, "--") != 0) std::snprintf(gw, sizeof(gw), "%s", _scene.gw);
    PingCtx c;
    if (do_ping(gw, c)) {
        std::snprintf(_scene.ping_gw, sizeof(_scene.ping_gw), "%s avg %ums loss %d%%", gw,
                      unsigned(c.sum_ms / std::max(c.recv, 1)),
                      int((c.sent - c.recv) * 100 / std::max(c.sent, 1)));
    } else {
        std::snprintf(_scene.ping_gw, sizeof(_scene.ping_gw), "%s timeout / 100%% loss", gw);
    }

    PingCtx c2;
    if (do_ping("1.1.1.1", c2)) {
        std::snprintf(_scene.ping_net, sizeof(_scene.ping_net), "1.1.1.1 avg %ums loss %d%%",
                      unsigned(c2.sum_ms / std::max(c2.recv, 1)),
                      int((c2.sent - c2.recv) * 100 / std::max(c2.sent, 1)));
    } else {
        std::snprintf(_scene.ping_net, sizeof(_scene.ping_net), "1.1.1.1 timeout / 100%% loss");
    }
    _scene.ping_done = true;
    _scene.busy      = false;
    audio::play_tone(1320, 0.04f, 0.5f);
    render_now();
}

void AppWifiTest::run_lan()
{
    if (!ensure_connected()) {
        std::snprintf(_scene.lan_note, sizeof(_scene.lan_note), "connect Wi-Fi first");
        return;
    }
    refresh_link();
    _scene.busy = true;
    std::snprintf(_scene.lan_note, sizeof(_scene.lan_note), "ARP sweeping...");
    render_now();

    _scene.lan_count = 0;
    _scene.lan_done  = false;

    esp_netif_t* nif = sta_netif();
    esp_netif_ip_info_t ipi = {};
    if (!nif || esp_netif_get_ip_info(nif, &ipi) != ESP_OK || ipi.ip.addr == 0) {
        std::snprintf(_scene.lan_note, sizeof(_scene.lan_note), "no IP address");
        _scene.busy = false;
        return;
    }
    char own[16];
    ip_to_str_u32(ipi.ip.addr, own, sizeof(own));
    int a, b, c, d;
    if (std::sscanf(own, "%d.%d.%d.%d", &a, &b, &c, &d) != 4) {
        _scene.busy = false;
        return;
    }

    struct netif* lwip_netif = static_cast<struct netif*>(esp_netif_get_netif_impl(nif));
    if (!lwip_netif) {
        std::snprintf(_scene.lan_note, sizeof(_scene.lan_note), "no network interface");
        _scene.busy = false;
        return;
    }
    // Ping the gateway once so the connected link definitely has its ARP entry.
    char gwb[20];
    std::snprintf(gwb, sizeof(gwb), "%d.%d.%d.1", a, b, c);
    if (std::strcmp(_scene.gw, "--") != 0) std::snprintf(gwb, sizeof(gwb), "%s", _scene.gw);
    PingCtx cgw;
    const bool gw_ok = do_ping(gwb, cgw, 1);
    mclog::tagInfo(kTag, "lan base={}.{}.{}.{} gw={} ping={} arp_ping={}", a, b, c, d, gwb,
                   gw_ok ? "ok" : "fail", int(s_last_arp_err));

    // Send real ARP requests from the lwIP thread so replies populate the ARP table.
    err_t last_call = ERR_OK;
    for (int host = 1; host < 255; ++host) {
        if (host == d) continue;
        ArpReqCall req = {};
        req.netif      = lwip_netif;
        IP4_ADDR(&req.ip, a, b, c, host);
        last_call = tcpip_api_call(arp_req_call, &req.call);
        if ((host & 3) == 0) vTaskDelay(pdMS_TO_TICKS(2));
    }
    vTaskDelay(pdMS_TO_TICKS(800));
    mclog::tagInfo(kTag, "ARP requests sent; call_rc={} etharp_rc={} netif_up={} link_up={}",
                   int(last_call), int(s_last_arp_err), netif_is_up(lwip_netif) ? 1 : 0,
                   netif_is_link_up(lwip_netif) ? 1 : 0);

    struct Found { uint32_t ip; uint8_t mac_raw[6]; char mac[18]; };
    std::vector<Found> found;
    ip4_addr_t* ipaddr = nullptr;
    struct netif* entry_netif = nullptr;
    struct eth_addr* eth = nullptr;
    for (size_t i = 0; i < 32; ++i) {
        // 0 = empty slot, not end of table: keep walking the remaining slots.
        if (!etharp_get_entry(i, &ipaddr, &entry_netif, &eth)) continue;
        if (!ipaddr || !eth) continue;
        const uint32_t v = ip4_addr_get_u32(ipaddr);
        const uint32_t o = ip4_addr_get_u32(reinterpret_cast<const ip4_addr_t*>(&ipi.ip));
        // IPs are stored in network byte order; on this little-endian MCU the /24
        // prefix is the low 24 bits, not the high 24.
        if ((v & 0x00FFFFFFu) != (o & 0x00FFFFFFu)) continue;
        Found f;
        f.ip = v;
        std::memcpy(f.mac_raw, eth->addr, 6);
        std::snprintf(f.mac, sizeof(f.mac), "%02X:%02X:%02X:%02X:%02X:%02X", eth->addr[0],
                      eth->addr[1], eth->addr[2], eth->addr[3], eth->addr[4], eth->addr[5]);
        found.push_back(f);
    }
    std::sort(found.begin(), found.end(),
              [](const Found& x, const Found& y) { return x.ip < y.ip; });
    int n = std::min<int>(found.size(), view::LanMaxDevices);
    const uint32_t gw_v = ip4_addr_get_u32(reinterpret_cast<const ip4_addr_t*>(&ipi.gw));
    const uint32_t self_v = ip4_addr_get_u32(reinterpret_cast<const ip4_addr_t*>(&ipi.ip));
    for (int i = 0; i < n; ++i) {
        ip_to_str_u32(found[i].ip, _scene.lan[i].ip, sizeof(_scene.lan[i].ip));
        std::snprintf(_scene.lan[i].mac, sizeof(_scene.lan[i].mac), "%s", found[i].mac);
        classify_lan(found[i].mac_raw, found[i].ip, gw_v, self_v, _scene.lan[i]);
    }
    _scene.lan_count = n;
    _scene.lan_done  = true;
    _scene.lan_scroll = 0;
    mclog::tagInfo(kTag, "arp entries total={}", int(found.size()));
    if (n == 0) {
        std::snprintf(_scene.lan_note, sizeof(_scene.lan_note), "no devices found");
    }
    mclog::tagInfo(kTag, "ARP scan found {} (showing {})", int(found.size()), n);
    _scene.busy = false;
    audio::play_tone(1320, 0.04f, 0.5f);
    render_now();
}

void AppWifiTest::run_ports()
{
    if (!ensure_connected()) {
        std::snprintf(_scene.port_note, sizeof(_scene.port_note), "connect Wi-Fi first");
        return;
    }
    refresh_link();
    _scene.busy = true;
    _scene.port_done = false;
    std::snprintf(_scene.port_note, sizeof(_scene.port_note), "testing...");
    render_now();

    char target[20] = "192.168.1.1";
    if (std::strcmp(_scene.gw, "--") != 0) std::snprintf(target, sizeof(target), "%s", _scene.gw);
    std::snprintf(_scene.port_target, sizeof(_scene.port_target), "%s", target);

    static const uint16_t kPorts[7] = {22, 53, 80, 443, 8080, 8443, 8008};
    for (int i = 0; i < 7; ++i) {
        _scene.ports[i].port = kPorts[i];
        _scene.ports[i].open = false;
        _scene.ports[i].ms   = 0;
        int s = socket(AF_INET, SOCK_STREAM, 0);
        if (s < 0) continue;
        int flags = fcntl(s, F_GETFL, 0);
        fcntl(s, F_SETFL, flags | O_NONBLOCK);
        struct sockaddr_in sa = {};
        sa.sin_family         = AF_INET;
        sa.sin_port           = htons(kPorts[i]);
        sa.sin_addr.s_addr    = inet_addr(target);
        const uint32_t t0     = GetHAL().millis();
        int rc                = connect(s, reinterpret_cast<sockaddr*>(&sa), sizeof(sa));
        bool open             = false;
        if (rc == 0) {
            open = true;
        } else if (errno == EINPROGRESS) {
            fd_set wfds;
            FD_ZERO(&wfds);
            FD_SET(s, &wfds);
            struct timeval tv = {.tv_sec = 0, .tv_usec = 350000};
            if (select(s + 1, nullptr, &wfds, nullptr, &tv) > 0) {
                int err = 0;
                socklen_t len = sizeof(err);
                getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &len);
                open = (err == 0);
            }
        }
        const uint32_t dt = GetHAL().millis() - t0;
        _scene.ports[i].open = open;
        _scene.ports[i].ms   = uint16_t(std::min<uint32_t>(dt, 65535));
        ::close(s);
    }
    _scene.port_done = true;
    _scene.busy      = false;
    audio::play_tone(1320, 0.04f, 0.5f);
    render_now();
}

void AppWifiTest::onRunning()
{
    if (_key_manager) {
        const auto ev = _key_manager->update();
        if (ev == input::KeyEvent::GoHome) {
            close();
            return;
        }
        if (ev == input::KeyEvent::GoNext) {
            _scene.page = (_scene.page + 1) % view::kPageCount;
            refresh_link();
            render_now();
            if (_scene.page == view::kPageRadar && !_scene.lan_done) {
                run_lan();
            } else if (_scene.page == view::kPageRadar && _scene.ap_count == 0) {
                run_scan();
            }
        } else if (ev == input::KeyEvent::GoPrevious) {
            _scene.page = (_scene.page + view::kPageCount - 1) % view::kPageCount;
            refresh_link();
            render_now();
            if (_scene.page == view::kPageRadar && !_scene.lan_done) {
                run_lan();
            } else if (_scene.page == view::kPageRadar && _scene.ap_count == 0) {
                run_scan();
            }
        }
    }

    const uint32_t now = GetHAL().millis();
    if (now - _last_poll >= 600) {
        _last_poll = now;
        const bool was = _scene.connected;
        refresh_link();
        if (_scene.connected && !was) {
            render_now();
        }
        if (_scene.connected && !_auto_scanned && _scene.page == view::kPageScan) {
            _auto_scanned = true;
            run_scan();
            return;
        }
    }

    if (_view) {
        if (now - _last_render >= 20) {
            _last_render = now;
            const int action = _view->update(_scene);
            const int delta = _view->scroll_delta();
            if (action == view::kWifiTap) {
                switch (_scene.page) {
                    case view::kPageScan: {
                        if (_scene.sel >= 0) {
                            _scene.sel = -1;
                            render_now();
                        } else {
                            const int row = _view ? _view->last_row() : -1;
                            if (row >= 0 && row < _scene.ap_count) {
                                _scene.sel = row;
                                render_now();
                            } else {
                                run_scan();
                            }
                        }
                        break;
                    }
                    case view::kPageRadar: {
                        if (_scene.radar_sel >= 0 || _scene.radar_sel_lan >= 0) {
                            _scene.radar_sel = -1;
                            _scene.radar_sel_lan = -1;
                            render_now();
                        } else {
                            const int ap_idx  = _view ? _view->last_radar_idx() : -1;
                            const int lan_idx = _view ? _view->last_radar_lan() : -1;
                            if (ap_idx >= 0 && ap_idx < _scene.ap_count) {
                                _scene.radar_sel = ap_idx;
                                render_now();
                            } else if (lan_idx >= 0 && lan_idx < _scene.lan_count) {
                                _scene.radar_sel_lan = lan_idx;
                                render_now();
                            } else {
                                run_scan();
                                if (!_scene.lan_done) run_lan();
                            }
                        }
                        break;
                    }
                    case view::kPagePing: run_ping(); break;
                    case view::kPageLan: run_lan(); break;
                    case view::kPagePort: run_ports(); break;
                    default: refresh_link(); render_now(); break;
                }
            } else if (action == view::kWifiScroll) {
                if (_scene.page == view::kPageLan) {
                    const int maxs = std::max(0, _scene.lan_count - view::LanVisibleRows);
                    const int step = (delta < 0) ? 3 : -3;  // swipe up = lower items
                    _scene.lan_scroll = std::clamp(_scene.lan_scroll + step, 0, maxs);
                    render_now();
                }
            }
        }
    }
}

void AppWifiTest::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    _view.reset();
    _key_manager.reset();
    GetHAL().invalidateMooncakeFrame();
}
