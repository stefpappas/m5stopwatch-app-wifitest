/*
 * SPDX-License-Identifier: MIT
 */
#include "view.h"
#include <hal/hal.h>
#include <cstring>

namespace {
constexpr auto BackgroundColor = mcui::render::Color::FromHex(0x060a12);

bool same_scene(const view::WifiScene& a, const view::WifiScene& b)
{
    if (a.page != b.page || a.busy != b.busy || a.ap_count != b.ap_count || a.radar_sel != b.radar_sel || a.radar_sel_lan != b.radar_sel_lan ||
        a.connected != b.connected || a.link_rssi != b.link_rssi || a.link_ch != b.link_ch ||
        a.lan_count != b.lan_count || a.lan_done != b.lan_done || a.port_done != b.port_done ||
        a.ping_done != b.ping_done) {
        return false;
    }
    return std::strcmp(a.scan_note, b.scan_note) == 0 &&
           std::strcmp(a.link_ssid, b.link_ssid) == 0 && std::strcmp(a.ip, b.ip) == 0 &&
           std::strcmp(a.gw, b.gw) == 0 && std::strcmp(a.dns, b.dns) == 0 &&
           std::strcmp(a.ping_gw, b.ping_gw) == 0 && std::strcmp(a.ping_net, b.ping_net) == 0 &&
           std::strcmp(a.port_target, b.port_target) == 0 &&
           std::memcmp(a.aps, b.aps, sizeof(a.aps)) == 0 &&
           std::memcmp(a.lan, b.lan, sizeof(a.lan)) == 0 &&
           std::memcmp(a.ports, b.ports, sizeof(a.ports)) == 0;
}
}  // namespace

namespace view {

WifiTestView::WifiTestView()
    : _caps(GetHAL().getMooncakeDisplay().Caps()),
      _strip(_caps.width * StripRows),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = mcui::render::RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size(),
                   .clear_color       = BackgroundColor})
{
}

int WifiTestView::update(const WifiScene& scene)
{
    if (GetHAL().refreshMooncakeFrameIfNeeded(_compositor)) {
        _touch_down  = false;
        _drawn_valid = false;
    }

    const auto tp = GetHAL().getTouchPoint();
    const bool down = tp.num > 0;
    if (down && !_touch_down) {
        _touch_down = true;
        _down_x = _last_x = tp.x;
        _down_y = _last_y = tp.y;
        _last_row = -1;
        _last_radar_idx = -1;
        _last_radar_lan = -1;
        if (scene.page == kPageScan && tp.y >= 96 && tp.y < 96 + 8 * 40 && tp.x >= 48 &&
            tp.x <= 418) {
            _last_row = (tp.y - 96) / 40;
        }
        if (scene.page == kPageRadar) {
            int best_d2 = 30 * 30;
            int best_ap = -1, best_lan = -1;
            const int n_ap = std::min(scene.ap_count, 48);
            for (int i = 0; i < n_ap; ++i) {
                int dx = 0, dy = 0;
                radar_dot_pos(scene.aps[i], dx, dy);
                const int ddx = tp.x - (kRadarCx + dx);
                const int ddy = tp.y - (kRadarCy + dy);
                const int d2  = ddx * ddx + ddy * ddy;
                if (d2 < best_d2) {
                    best_d2  = d2;
                    best_ap  = i;
                    best_lan = -1;
                }
            }
            const int n_lan = std::min(scene.lan_count, LanMaxDevices);
            for (int i = 0; i < n_lan; ++i) {
                int dx = 0, dy = 0;
                radar_lan_pos(scene.lan[i], dx, dy);
                const int ddx = tp.x - (kRadarCx + dx);
                const int ddy = tp.y - (kRadarCy + dy);
                const int d2  = ddx * ddx + ddy * ddy;
                if (d2 < best_d2) {
                    best_d2  = d2;
                    best_ap  = -1;
                    best_lan = i;
                }
            }
            _last_radar_idx = best_ap;
            _last_radar_lan = best_lan;
        }
    } else if (down && _touch_down) {
        _last_x = tp.x;
        _last_y = tp.y;
    } else if (!down && _touch_down) {
        _touch_down = false;
        const int dx = _last_x - _down_x;
        const int dy = _last_y - _down_y;
        _scroll_delta = 0;
        if (scene.page == kPageLan && std::abs(dy) > 14 && std::abs(dy) > std::abs(dx)) {
            _pending_action = kWifiScroll;
            _scroll_delta   = dy * 3;  // amplify swipes a little
        } else {
            _pending_action = kWifiTap;
        }
    }

    if (!_drawn_valid || !same_scene(scene, _drawn)) {
        render(scene);
        _drawn       = scene;
        _drawn_valid = true;
    }
    const int action = _pending_action;
    _pending_action  = kWifiNone;
    return action;
}

void WifiTestView::render(const WifiScene& scene)
{
    const mcui::render::Rect screen{0, 0, _caps.width, _caps.height};
    _list.Clear();
    mcui::render::Canvas canvas(_list, screen);
    draw_wifi_scene(canvas, screen, scene);
    _compositor.RenderFrame(_list);
}

}  // namespace view
