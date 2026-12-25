/*
 * SPDX-License-Identifier: MIT
 * Wi-Fi / LAN network diagnostics scene (own-network testing).
 */
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <UiMontserrat16.h>
#include <UiMontserrat24.h>
#include <UiMontserrat28.h>
#include <UiMontserrat36.h>
#include <mooncake_ui/render/canvas.h>

namespace view {

inline constexpr int WifiSceneCommands = 230;
inline constexpr int LanMaxDevices = 32;
inline constexpr int LanVisibleRows = 6;

enum WifiPage : int { kPageScan = 0, kPageRadar = 1, kPageLink = 2, kPagePing = 3, kPageLan = 4, kPagePort = 5, kPageCount = 6 };

enum WifiAction : int { kWifiNone = -1, kWifiTap = 1, kWifiScroll = 2 };

struct WifiApRow {
    char ssid[20] = {};
    int16_t rssi  = 0;
    uint8_t ch    = 0;
    char sec[10]  = {};
    char bssid[18] = {};
};

enum LanKind : uint8_t {
    kLanUnknown = 0,
    kLanRouter,
    kLanPc,
    kLanPhone,
    kLanCamera,
    kLanTv,
    kLanPrinter,
    kLanIot,
    kLanWatch,
    kLanSpeaker,
    kLanNas,
    kLanConsole,
};

struct LanRow {
    char ip[16]  = {};
    char mac[18] = {};
    uint8_t kind = kLanUnknown;
    char kind_name[10] = "DEVICE";
};

struct PortRow {
    uint16_t port = 0;
    bool open     = false;
    uint16_t ms   = 0;
};

struct WifiScene {
    int page     = kPageScan;
    bool busy    = false;

    // Scan page
    int ap_count = 0;
    int sel      = -1;
    WifiApRow aps[48];
    int radar_sel = -1;
    int radar_sel_lan = -1;
    uint8_t ch_count[15] = {};
    char scan_note[40] = "tap to scan";

    // Link page
    bool connected = false;
    bool have_info = false;
    char link_ssid[24] = "not connected";
    char ip[16] = "--";
    char gw[16] = "--";
    char dns[16] = "--";
    int link_rssi = 0;
    int link_ch   = 0;

    // Ping page
    bool ping_done = false;
    char ping_gw[48]  = "tap to run ping";
    char ping_net[48] = "";

    // LAN page
    bool lan_done     = false;
    int lan_count     = 0;
    int lan_scroll    = 0;
    LanRow lan[LanMaxDevices];
    char lan_note[40] = "tap to scan LAN";

    // Port page
    bool port_done = false;
    char port_target[24] = "--";
    PortRow ports[7];
    char port_note[40] = "tap to test gateway ports";
};

inline constexpr int kRadarCx = 233;
inline constexpr int kRadarCy = 188;

inline void radar_dot_pos(const WifiApRow& a, int& dx, int& dy)
{
    uint32_t h = 2166136261u;
    for (const char* p = a.bssid; *p; ++p) h = (h ^ uint8_t(*p)) * 16777619u;
    const float ang = float(h % 360) * 3.14159265f / 180.0f;
    const int pct = std::clamp((int(a.rssi) + 100) * 100 / 70, 0, 100);
    const float rr = 30.0f + (100 - pct) * 0.82f;
    // Reversed map orientation (180 degrees).
    dx = -int(std::cos(ang) * rr);
    dy = -int(std::sin(ang) * rr);
}

inline void radar_lan_pos(const LanRow& row, int& dx, int& dy)
{
    int host = 1;
    const char* dot = std::strrchr(row.ip, '.');
    if (dot) host = std::atoi(dot + 1);
    const float ang = float((host * 137 + 41) % 360) * 3.14159265f / 180.0f;
    const float rr = 92.0f + float((host * 7) % 3) * 8.0f;
    dx = -int(std::cos(ang) * rr);
    dy = -int(std::sin(ang) * rr);
}

inline mcui::render::Color lan_kind_color(uint8_t kind)
{
    using namespace mcui::render;
    switch (kind) {
        case kLanRouter: return Color::FromHex(0x32d74b);
        case kLanPc: return Color::FromHex(0x38bdf8);
        case kLanPhone: return Color::FromHex(0xf472b6);
        case kLanCamera: return Color::FromHex(0xfbbf24);
        case kLanTv: return Color::FromHex(0xc4b5fd);
        case kLanPrinter: return Color::FromHex(0xf1f5ff);
        case kLanIot: return Color::FromHex(0x5eead4);
        case kLanWatch: return Color::FromHex(0x38bdf8);
        case kLanSpeaker: return Color::FromHex(0xfdba74);
        case kLanNas: return Color::FromHex(0x93c5fd);
        case kLanConsole: return Color::FromHex(0xff6b6b);
        default: return Color::FromHex(0x7c8ea3);
    }
}

inline void draw_lan_icon(mcui::render::Canvas& canvas, uint32_t& cmd, int x, int y, uint8_t kind)
{
    using namespace mcui::render;
    constexpr auto Accent = Color::FromHex(0x38bdf8);
    constexpr auto Text   = Color::FromHex(0xe6edf5);
    constexpr auto Dim    = Color::FromHex(0x7c8ea3);
    constexpr auto Good   = Color::FromHex(0x32d74b);

    switch (kind) {
        case kLanRouter:
            canvas.RoundRect(cmd++, {int16_t(x), int16_t(y + 12), 28, 11}, 4,
                             Color::FromHex(0x12304a), 1, Accent);
            canvas.Line(cmd++, {int16_t(x + 7), int16_t(y + 12)}, {int16_t(x + 4), int16_t(y + 2)}, 2,
                        Accent);
            canvas.Line(cmd++, {int16_t(x + 21), int16_t(y + 12)}, {int16_t(x + 24), int16_t(y + 2)}, 2,
                        Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 5), int16_t(y + 15), 4, 4}, 2, Good);
            break;
        case kLanPc:
            canvas.RoundRect(cmd++, {int16_t(x + 2), int16_t(y + 1), 24, 17}, 3,
                             Color::FromHex(0x102033), 2, Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 10), int16_t(y + 20), 8, 4}, 2, Dim);
            canvas.RoundRect(cmd++, {int16_t(x + 5), int16_t(y + 24), 18, 3}, 1, Dim);
            break;
        case kLanPhone:
            canvas.RoundRect(cmd++, {int16_t(x + 7), int16_t(y + 1), 14, 25}, 4,
                             Color::FromHex(0x102033), 2, Text);
            canvas.RoundRect(cmd++, {int16_t(x + 12), int16_t(y + 22), 4, 2}, 1, Dim);
            break;
        case kLanCamera:
            canvas.RoundRect(cmd++, {int16_t(x + 2), int16_t(y + 6), 24, 16}, 4,
                             Color::FromHex(0x102033), 2, Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 9), int16_t(y + 10), 10, 10}, 5, Accent);
            canvas.Line(cmd++, {int16_t(x + 10), int16_t(y + 6)}, {int16_t(x + 16), int16_t(y + 1)}, 2,
                        Dim);
            break;
        case kLanTv:
            canvas.RoundRect(cmd++, {int16_t(x), int16_t(y + 3), 28, 17}, 3,
                             Color::FromHex(0x102033), 2, Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 9), int16_t(y + 21), 10, 3}, 1, Dim);
            canvas.Line(cmd++, {int16_t(x + 14), int16_t(y + 20)}, {int16_t(x + 8), int16_t(y + 26)}, 2,
                        Dim);
            canvas.Line(cmd++, {int16_t(x + 14), int16_t(y + 20)}, {int16_t(x + 20), int16_t(y + 26)}, 2,
                        Dim);
            break;
        case kLanPrinter:
            canvas.RoundRect(cmd++, {int16_t(x + 6), int16_t(y + 1), 16, 8}, 2, Text);
            canvas.RoundRect(cmd++, {int16_t(x + 1), int16_t(y + 9), 26, 14}, 3,
                             Color::FromHex(0x102033), 2, Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 7), int16_t(y + 19), 14, 5}, 1, Text);
            break;
        case kLanIot:
            canvas.RoundRect(cmd++, {int16_t(x + 4), int16_t(y + 4), 20, 20}, 4,
                             Color::FromHex(0x102033), 2, Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 10), int16_t(y + 10), 8, 8}, 2, Accent);
            canvas.Line(cmd++, {int16_t(x), int16_t(y + 10)}, {int16_t(x + 4), int16_t(y + 10)}, 2, Dim);
            canvas.Line(cmd++, {int16_t(x), int16_t(y + 18)}, {int16_t(x + 4), int16_t(y + 18)}, 2, Dim);
            break;
        case kLanWatch:
            canvas.RoundRect(cmd++, {int16_t(x + 5), int16_t(y), 18, 26}, 8,
                             Color::FromHex(0x102033), 2, Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 11), int16_t(y + 8), 6, 10}, 3, Good);
            break;
        case kLanSpeaker:
            canvas.RoundRect(cmd++, {int16_t(x + 6), int16_t(y + 1), 16, 24}, 5,
                             Color::FromHex(0x102033), 2, Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 10), int16_t(y + 13), 8, 8}, 4, Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 12), int16_t(y + 5), 4, 4}, 2, Dim);
            break;
        case kLanNas:
            canvas.RoundRect(cmd++, {int16_t(x + 2), int16_t(y + 3), 24, 10}, 2,
                             Color::FromHex(0x102033), 1, Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 2), int16_t(y + 15), 24, 10}, 2,
                             Color::FromHex(0x102033), 1, Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 19), int16_t(y + 7), 3, 3}, 1, Good);
            canvas.RoundRect(cmd++, {int16_t(x + 19), int16_t(y + 19), 3, 3}, 1, Good);
            break;
        case kLanConsole:
            canvas.RoundRect(cmd++, {int16_t(x), int16_t(y + 7), 28, 15}, 7,
                             Color::FromHex(0x102033), 2, Accent);
            canvas.RoundRect(cmd++, {int16_t(x + 5), int16_t(y + 13), 8, 3}, 1, Text);
            canvas.RoundRect(cmd++, {int16_t(x + 19), int16_t(y + 11), 4, 4}, 2, Good);
            canvas.RoundRect(cmd++, {int16_t(x + 22), int16_t(y + 15), 4, 4}, 2, Color::FromHex(0xff453a));
            break;
        default:
            canvas.RoundRect(cmd++, {int16_t(x + 3), int16_t(y + 2), 22, 22}, 11,
                             Color::FromHex(0x102033), 2, Dim);
            canvas.RoundRect(cmd++, {int16_t(x + 12), int16_t(y + 6), 4, 9}, 2, Text);
            canvas.RoundRect(cmd++, {int16_t(x + 12), int16_t(y + 17), 4, 4}, 2, Text);
            break;
    }
}

inline void draw_wifi_scene(mcui::render::Canvas& canvas, const mcui::render::Rect& screen,
                            const WifiScene& sc)
{
    using namespace mcui::render;

    constexpr auto Bg     = Color::FromHex(0x060a12);
    constexpr auto Card   = Color::FromHex(0x0d1524);
    constexpr auto CardEd = Color::FromHex(0x1a2940);
    constexpr auto Text   = Color::FromHex(0xe6edf5);
    constexpr auto Dim    = Color::FromHex(0x7c8ea3);
    constexpr auto Accent = Color::FromHex(0x38bdf8);
    constexpr auto Good   = Color::FromHex(0x32d74b);
    constexpr auto Warn   = Color::FromHex(0xfbbf24);
    constexpr auto Bad    = Color::FromHex(0xff453a);

    const int cx = screen.x + screen.width / 2;
    canvas.FillRect(1, screen, Bg);

    const char* title = "Wi-Fi Test";
    switch (sc.page) {
        case kPageScan: title = "Wi-Fi Scan"; break;
        case kPageRadar: title = "Wi-Fi Radar"; break;
        case kPageLink: title = "Link"; break;
        case kPagePing: title = "Ping"; break;
        case kPageLan: title = "LAN Devices"; break;
        case kPagePort: title = "Port Check"; break;
        default: break;
    }
    const auto ts = UiMontserrat24.MeasureText(title, std::strlen(title));
    canvas.Text(2, {int16_t(cx - ts.width / 2), 42}, title, UiMontserrat24, Text);

    uint32_t cmd = 3;
    // Page dots.
    {
        const int total_w = (kPageCount - 1) * 14 + 8;
        for (int i = 0; i < kPageCount; ++i) {
            const bool on = (i == sc.page);
            canvas.RoundRect(cmd++, {int16_t(cx - total_w / 2 + i * 14), 76, int16_t(on ? 8 : 6),
                                     int16_t(on ? 8 : 6)},
                             int16_t(on ? 4 : 3), on ? Accent : CardEd);
        }
    }

    if (sc.page == kPageScan) {
        if (sc.ap_count <= 0) {
            const auto ns = UiMontserrat16.MeasureText(sc.scan_note, std::strlen(sc.scan_note));
            canvas.Text(cmd++, {int16_t(cx - ns.width / 2), 200}, sc.scan_note, UiMontserrat16, Dim);
        }
        for (int i = 0; i < sc.ap_count && i < 8; ++i) {
            const auto& a = sc.aps[i];
            const int16_t y = int16_t(96 + i * 40);
            canvas.RoundRect(cmd++, {48, y, 370, 36}, 10, Card, 1,
                             (i == sc.sel) ? Accent : CardEd);
            canvas.Text(cmd++, {58, int16_t(y + 7)}, a.ssid, UiMontserrat16, Text);
            const auto cs = Color::FromHex(0x38bdf8);
            canvas.Text(cmd++, {304, int16_t(y + 7)}, a.sec, UiMontserrat16,
                        std::strcmp(a.sec, "OPEN") == 0 ? Warn : cs);
            char rb[12];
            std::snprintf(rb, sizeof(rb), "%d", int(a.rssi));
            canvas.Text(cmd++, {360, int16_t(y + 7)}, rb, UiMontserrat16,
                        a.rssi > -65 ? Good : (a.rssi > -78 ? Warn : Bad));
            char cb[8];
            std::snprintf(cb, sizeof(cb), "c%d", int(a.ch));
            canvas.Text(cmd++, {404, int16_t(y + 7)}, cb, UiMontserrat16, Dim);
        }
        if (sc.ap_count > 0) {
            const char* foot = (sc.sel >= 0) ? "tap to close" : "tap a network for details";
            const auto fs = UiMontserrat16.MeasureText(foot, std::strlen(foot));
            canvas.Text(cmd++, {int16_t(cx - fs.width / 2), 430}, foot, UiMontserrat16, Dim);
        }
        if (sc.sel >= 0 && sc.sel < sc.ap_count) {
            const auto& a = sc.aps[sc.sel];
            canvas.RoundRect(cmd++, {44, 152, 378, 204}, 20, Color::FromHex(0x08111f), 2, Accent);
            const auto ss = UiMontserrat24.MeasureText(a.ssid, std::strlen(a.ssid));
            canvas.Text(cmd++, {int16_t(cx - ss.width / 2), 166}, a.ssid, UiMontserrat24, Text);
            char l1[40], l2[40], l3[40];
            std::snprintf(l1, sizeof(l1), "BSSID %s", a.bssid);
            std::snprintf(l2, sizeof(l2), "CH %d   %d dBm", int(a.ch), int(a.rssi));
            const int pct = std::clamp((int(a.rssi) + 100) * 100 / 70, 0, 100);
            std::snprintf(l3, sizeof(l3), "%s   signal %d%%", a.sec, pct);
            canvas.Text(cmd++, {62, 210}, l1, UiMontserrat16, Text);
            canvas.Text(cmd++, {62, 240}, l2, UiMontserrat16, Text);
            canvas.Text(cmd++, {62, 270}, l3, UiMontserrat16, Dim);
            const char* band = (a.ch <= 14) ? "2.4 GHz band" : "5 GHz band";
            canvas.Text(cmd++, {62, 300}, band, UiMontserrat16, Dim);
        }
    } else if (sc.page == kPageRadar) {
        const int rcx = kRadarCx, rcy = kRadarCy;
        const int16_t radii[3] = {42, 78, 114};
        for (int i = 2; i >= 0; --i) {
            const int r = radii[i];
            canvas.RoundRect(cmd++, {int16_t(rcx - r), int16_t(rcy - r), int16_t(r * 2), int16_t(r * 2)},
                             int16_t(r), Color::FromHex(0x08101c), 1, CardEd);
        }
        canvas.Line(cmd++, {int16_t(rcx - 114), int16_t(rcy)}, {int16_t(rcx + 114), int16_t(rcy)}, 1,
                    Color::FromHex(0x122033));
        canvas.Line(cmd++, {int16_t(rcx), int16_t(rcy - 114)}, {int16_t(rcx), int16_t(rcy + 114)}, 1,
                    Color::FromHex(0x122033));
        canvas.RoundRect(cmd++, {int16_t(rcx - 5), int16_t(rcy - 5), 10, 10}, 5, Accent);

        const int radar_n = std::min(sc.ap_count, 48);
        const int lan_n   = std::min(sc.lan_count, LanMaxDevices);
        if (radar_n <= 0 && lan_n <= 0) {
            const char* msg = "tap to scan";
            const auto ms = UiMontserrat16.MeasureText(msg, std::strlen(msg));
            canvas.Text(cmd++, {int16_t(cx - ms.width / 2), int16_t(rcy + 130)}, msg, UiMontserrat16,
                        Dim);
        }
        for (int i = radar_n - 1; i >= 0; --i) {
            const auto& a = sc.aps[i];
            int dx = 0, dy = 0;
            radar_dot_pos(a, dx, dy);
            const auto dot_col = (i == 0) ? Good : (a.rssi > -65 ? Accent : (a.rssi > -78 ? Warn : Bad));
            const int16_t dsz = (i == 0) ? 13 : (a.rssi > -65 ? 10 : 8);
            if (i == sc.radar_sel) {
                canvas.RoundRect(cmd++, {int16_t(rcx + dx - 11), int16_t(rcy + dy - 11), 22, 22}, 11,
                                 Color::FromHex(0x08101c), 2, Text);
            }
            canvas.RoundRect(cmd++, {int16_t(rcx + dx - dsz / 2), int16_t(rcy + dy - dsz / 2), dsz, dsz},
                             int16_t(dsz / 2), dot_col);
        }
        for (int i = lan_n - 1; i >= 0; --i) {
            int dx = 0, dy = 0;
            radar_lan_pos(sc.lan[i], dx, dy);
            if (i == sc.radar_sel_lan) {
                canvas.RoundRect(cmd++, {int16_t(rcx + dx - 12), int16_t(rcy + dy - 12), 24, 24}, 12,
                                 Color::FromHex(0x08101c), 2, Text);
            }
            canvas.RoundRect(cmd++, {int16_t(rcx + dx - 6), int16_t(rcy + dy - 6), 12, 12}, 6,
                             lan_kind_color(sc.lan[i].kind));
        }

        if (sc.radar_sel < 0 && sc.radar_sel_lan < 0) {
            char top[64];
            if (radar_n > 0) {
                std::snprintf(top, sizeof(top), "%s %d dBm   APs %d  LAN %d", sc.aps[0].ssid,
                              int(sc.aps[0].rssi), radar_n, lan_n);
            } else {
                std::snprintf(top, sizeof(top), "APs %d  LAN %d", radar_n, lan_n);
            }
            const auto ts2 = UiMontserrat16.MeasureText(top, std::strlen(top));
            canvas.Text(cmd++, {int16_t(cx - ts2.width / 2), 310}, top, UiMontserrat16, Text);
        }

        // Channel usage / congestion bars (2.4 GHz channels 1-13).
        const char* cl = "CHANNEL USAGE";
        const auto cls = UiMontserrat16.MeasureText(cl, std::strlen(cl));
        canvas.Text(cmd++, {int16_t(cx - cls.width / 2), 340}, cl, UiMontserrat16, Dim);
        constexpr int kBarX = 126, kBarY = 398, kBarW = 12, kBarGap = 4, kBarMaxH = 36;
        int max_cnt = 0;
        for (int ch = 1; ch <= 13; ++ch) {
            const int c = sc.ch_count[ch];
            if (c > max_cnt) max_cnt = c;
        }
        for (int ch = 1; ch <= 13; ++ch) {
            const int c = sc.ch_count[ch];
            const int16_t x = int16_t(kBarX + (ch - 1) * (kBarW + kBarGap));
            canvas.RoundRect(cmd++, {x, int16_t(kBarY - kBarMaxH), kBarW, kBarMaxH}, 3,
                             Color::FromHex(0x0c1626));
            if (c > 0) {
                const int h = std::min(kBarMaxH, 6 + c * (kBarMaxH - 6) / std::max(max_cnt, 3));
                const auto bc = (c >= 4) ? Bad : (c >= 2 ? Warn : Accent);
                canvas.RoundRect(cmd++, {x, int16_t(kBarY - h), kBarW, int16_t(h)}, 3, bc);
            } else {
                ++cmd;
            }
        }
        canvas.Text(cmd++, {kBarX - 14, 394}, "1", UiMontserrat16, Dim);
        canvas.Text(cmd++, {kBarX + 12 * (kBarW + kBarGap) + 6, 394}, "13", UiMontserrat16, Dim);
        if (max_cnt > 0 && sc.radar_sel < 0 && sc.radar_sel_lan < 0) {
            char mb[96];
            std::snprintf(mb, sizeof(mb), "tap a dot: info   tap empty: rescan");
            const auto mbs = UiMontserrat16.MeasureText(mb, std::strlen(mb));
            canvas.Text(cmd++, {int16_t(cx - mbs.width / 2), 428}, mb, UiMontserrat16, Dim);
        }

        if (sc.radar_sel >= 0 && sc.radar_sel < radar_n) {
            const auto& a = sc.aps[sc.radar_sel];
            canvas.RoundRect(cmd++, {40, 132, 386, 266}, 20, Color::FromHex(0x08111f), 2, Accent);
            const auto ss = UiMontserrat24.MeasureText(a.ssid, std::strlen(a.ssid));
            canvas.Text(cmd++, {int16_t(cx - ss.width / 2), 148}, a.ssid, UiMontserrat24, Text);
            char l1[40], l2[40], l3[40], l4[40];
            std::snprintf(l1, sizeof(l1), "BSSID %s", a.bssid);
            std::snprintf(l2, sizeof(l2), "CH %d   %d dBm", int(a.ch), int(a.rssi));
            const int pct = std::clamp((int(a.rssi) + 100) * 100 / 70, 0, 100);
            std::snprintf(l3, sizeof(l3), "%s   signal %d%%", a.sec, pct);
            const bool is_connected = sc.connected && std::strcmp(a.ssid, sc.link_ssid) == 0;
            if (is_connected) std::snprintf(l4, sizeof(l4), "AP IP %s", sc.gw);
            else std::snprintf(l4, sizeof(l4), "IP unknown (not connected)");
            canvas.Text(cmd++, {58, 192}, l1, UiMontserrat16, Text);
            canvas.Text(cmd++, {58, 224}, l2, UiMontserrat16, Text);
            canvas.Text(cmd++, {58, 256}, l3, UiMontserrat16, Dim);
            canvas.Text(cmd++, {58, 288}, l4, UiMontserrat16, is_connected ? Good : Dim);
            const char* band = (a.ch <= 14) ? "2.4 GHz band" : "5 GHz band";
            canvas.Text(cmd++, {58, 320}, band, UiMontserrat16, Dim);
            const char* cls2 = "tap to close";
            const auto cs2 = UiMontserrat16.MeasureText(cls2, std::strlen(cls2));
            canvas.Text(cmd++, {int16_t(cx - cs2.width / 2), 360}, cls2, UiMontserrat16, Dim);
        } else if (sc.radar_sel_lan >= 0 && sc.radar_sel_lan < lan_n) {
            const auto& d = sc.lan[sc.radar_sel_lan];
            canvas.RoundRect(cmd++, {40, 132, 386, 266}, 20, Color::FromHex(0x08111f), 2, Accent);
            const auto ss = UiMontserrat24.MeasureText(d.ip, std::strlen(d.ip));
            canvas.Text(cmd++, {int16_t(cx - ss.width / 2), 148}, d.ip, UiMontserrat24, Text);
            char l1[40], l2[40], l3[40];
            std::snprintf(l1, sizeof(l1), "MAC %s", d.mac);
            std::snprintf(l2, sizeof(l2), "TYPE %s", d.kind_name);
            const char* l3s = "LAN device";
            std::snprintf(l3, sizeof(l3), "%s", l3s);
            canvas.Text(cmd++, {58, 198}, l1, UiMontserrat16, Text);
            canvas.Text(cmd++, {58, 236}, l2, UiMontserrat16, Accent);
            canvas.Text(cmd++, {58, 274}, l3, UiMontserrat16, Dim);
            const char* cls2 = "tap to close";
            const auto cs2 = UiMontserrat16.MeasureText(cls2, std::strlen(cls2));
            canvas.Text(cmd++, {int16_t(cx - cs2.width / 2), 348}, cls2, UiMontserrat16, Dim);
        }
    } else if (sc.page == kPageLink) {
        if (!sc.connected) {
            const char* msg = "Wi-Fi not connected";
            const auto ms = UiMontserrat24.MeasureText(msg, std::strlen(msg));
            canvas.Text(cmd++, {int16_t(cx - ms.width / 2), 180}, msg, UiMontserrat24, Warn);
            const char* sub = "enable Wi-Fi in Settings";
            const auto ss = UiMontserrat16.MeasureText(sub, std::strlen(sub));
            canvas.Text(cmd++, {int16_t(cx - ss.width / 2), 218}, sub, UiMontserrat16, Dim);
        } else {
            const auto ss = UiMontserrat24.MeasureText(sc.link_ssid, std::strlen(sc.link_ssid));
            canvas.Text(cmd++, {int16_t(cx - ss.width / 2), 102}, sc.link_ssid, UiMontserrat24, Text);

            char db[16];
            std::snprintf(db, sizeof(db), "%d dBm", sc.link_rssi);
            const auto ds = UiMontserrat36.MeasureText(db, std::strlen(db));
            const auto rc = sc.link_rssi > -65 ? Good : (sc.link_rssi > -78 ? Warn : Bad);
            canvas.Text(cmd++, {int16_t(cx - ds.width / 2), 136}, db, UiMontserrat36, rc);

            // Signal bar (dBm -100..-30).
            const int pct = std::clamp((sc.link_rssi + 100) * 100 / 70, 0, 100);
            canvas.RoundRect(cmd++, {90, 186, 286, 16}, 8, Card);
            const int w = 286 * pct / 100;
            if (w > 4) canvas.RoundRect(cmd++, {90, 186, int16_t(w), 16}, 8, rc);
            else ++cmd;
            char chb[24];
            std::snprintf(chb, sizeof(chb), "channel %d  %d%%", sc.link_ch, pct);
            const auto cs = UiMontserrat16.MeasureText(chb, std::strlen(chb));
            canvas.Text(cmd++, {int16_t(cx - cs.width / 2), 210}, chb, UiMontserrat16, Dim);

            char l1[40], l2[40], l3[40];
            std::snprintf(l1, sizeof(l1), "IP   %s", sc.ip);
            std::snprintf(l2, sizeof(l2), "GW   %s", sc.gw);
            std::snprintf(l3, sizeof(l3), "DNS  %s", sc.dns);
            canvas.Text(cmd++, {92, 254}, l1, UiMontserrat16, Text);
            canvas.Text(cmd++, {92, 284}, l2, UiMontserrat16, Text);
            canvas.Text(cmd++, {92, 314}, l3, UiMontserrat16, Text);
        }
    } else if (sc.page == kPagePing) {
        canvas.Text(cmd++, {60, 110}, "Gateway", UiMontserrat16, Dim);
        canvas.RoundRect(cmd++, {48, 132, 370, 52}, 12, Card);
        canvas.Text(cmd++, {62, 149}, sc.ping_gw, UiMontserrat16, Text);
        canvas.Text(cmd++, {60, 206}, "Internet (1.1.1.1)", UiMontserrat16, Dim);
        canvas.RoundRect(cmd++, {48, 228, 370, 52}, 12, Card);
        canvas.Text(cmd++, {62, 245}, sc.ping_net[0] ? sc.ping_net : "tap to run ping",
                    UiMontserrat16, Text);
        const char* foot = "tap to test gateway + internet";
        const auto fs = UiMontserrat16.MeasureText(foot, std::strlen(foot));
        canvas.Text(cmd++, {int16_t(cx - fs.width / 2), 430}, foot, UiMontserrat16, Dim);
    } else if (sc.page == kPageLan) {
        if (!sc.lan_done || sc.lan_count <= 0) {
            const auto ns = UiMontserrat16.MeasureText(sc.lan_note, std::strlen(sc.lan_note));
            canvas.Text(cmd++, {int16_t(cx - ns.width / 2), 190}, sc.lan_note, UiMontserrat16, Dim);
        }
        const int first = std::clamp(sc.lan_scroll, 0,
                                     std::max(0, sc.lan_count - LanVisibleRows));
        for (int k = 0; k < LanVisibleRows; ++k) {
            const int i = first + k;
            if (i >= sc.lan_count) break;
            const int16_t y = int16_t(98 + k * 44);
            canvas.RoundRect(cmd++, {48, y, 370, 38}, 10, Card);
            draw_lan_icon(canvas, cmd, 54, int16_t(y + 5), sc.lan[i].kind);
            canvas.Text(cmd++, {92, int16_t(y + 9)}, sc.lan[i].ip, UiMontserrat16, Text);
            canvas.Text(cmd++, {190, int16_t(y + 9)}, sc.lan[i].mac, UiMontserrat16, Dim);
            canvas.Text(cmd++, {330, int16_t(y + 9)}, sc.lan[i].kind_name, UiMontserrat16, Accent);
        }
        if (sc.lan_count > LanVisibleRows) {
            // Scroll position dots on the right edge.
            const int maxs = sc.lan_count - LanVisibleRows;
            const int pos = std::clamp(first, 0, maxs);
            const int16_t sy = int16_t(102 + (250 * pos) / std::max(1, maxs));
            canvas.RoundRect(cmd++, {424, 98, 5, 100}, 2,
                             Color::FromHex(0x162334));
            canvas.RoundRect(cmd++, {424, sy, 5, 28}, 2, Accent);
        }
        char foot[72];
        if (sc.lan_count > LanVisibleRows) {
            std::snprintf(foot, sizeof(foot), "%d-%d of %d  swipe to scroll", first + 1,
                          std::min(first + LanVisibleRows, sc.lan_count), sc.lan_count);
        } else {
            std::snprintf(foot, sizeof(foot), "tap to ARP-scan your /24");
        }
        const auto fs = UiMontserrat16.MeasureText(foot, std::strlen(foot));
        canvas.Text(cmd++, {int16_t(cx - fs.width / 2), 430}, foot, UiMontserrat16, Dim);
    } else if (sc.page == kPagePort) {
        char sub[40];
        std::snprintf(sub, sizeof(sub), "target %s", sc.port_target);
        const auto ss = UiMontserrat16.MeasureText(sub, std::strlen(sub));
        canvas.Text(cmd++, {int16_t(cx - ss.width / 2), 100}, sub, UiMontserrat16, Dim);
        for (int i = 0; i < 7; ++i) {
            const auto& p = sc.ports[i];
            const int16_t y = int16_t(124 + i * 36);
            if (!sc.port_done) break;
            canvas.RoundRect(cmd++, {64, y, 338, 30}, 8, Card);
            char pb[16];
            std::snprintf(pb, sizeof(pb), "%u", unsigned(p.port));
            canvas.Text(cmd++, {78, int16_t(y + 5)}, pb, UiMontserrat16, Text);
            if (p.open) {
                char ob[24];
                std::snprintf(ob, sizeof(ob), "OPEN %ums", unsigned(p.ms));
                canvas.Text(cmd++, {220, int16_t(y + 5)}, ob, UiMontserrat16, Good);
            } else {
                canvas.Text(cmd++, {220, int16_t(y + 5)}, "closed", UiMontserrat16, Dim);
            }
        }
        if (!sc.port_done) {
            const auto ns = UiMontserrat16.MeasureText(sc.port_note, std::strlen(sc.port_note));
            canvas.Text(cmd++, {int16_t(cx - ns.width / 2), 190}, sc.port_note, UiMontserrat16, Dim);
        }
        const char* foot = "tap to test gateway ports";
        const auto fs = UiMontserrat16.MeasureText(foot, std::strlen(foot));
        canvas.Text(cmd++, {int16_t(cx - fs.width / 2), 430}, foot, UiMontserrat16, Dim);
    }

    if (sc.busy) {
        const char* b = "working...";
        const auto bs = UiMontserrat16.MeasureText(b, std::strlen(b));
        canvas.Text(cmd++, {int16_t(cx - bs.width / 2), 390}, b, UiMontserrat16, Accent);
    }
    (void)CardEd;
}

}  // namespace view
