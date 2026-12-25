/*
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "wifi_scene.h"
#include <array>
#include <cstdint>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <vector>

namespace view {

class WifiTestView {
public:
    WifiTestView();
    int update(const WifiScene& scene);
    int last_row() const { return _last_row; }
    int scroll_delta() const { return _scroll_delta; }
    int last_radar_idx() const { return _last_radar_idx; }
    int last_radar_lan() const { return _last_radar_lan; }

private:
    static constexpr int16_t StripRows = 16;
    void render(const WifiScene& scene);

    bool _touch_down    = false;
    int _last_row       = -1;
    int _last_radar_idx = -1;
    int _last_radar_lan = -1;
    int _down_x = 0, _down_y = 0, _last_x = 0, _last_y = 0;
    int _scroll_delta   = 0;
    int _pending_action = kWifiNone;
    bool _drawn_valid   = false;
    WifiScene _drawn{};

    const mcui::render::DisplayCaps _caps;
    std::vector<uint16_t> _strip;
    std::array<mcui::render::DrawCmd, WifiSceneCommands> _commands{};
    std::array<mcui::render::DrawCmd, WifiSceneCommands> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace view
