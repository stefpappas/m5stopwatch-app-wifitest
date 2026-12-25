/*
 * SPDX-License-Identifier: MIT
 * Wi-Fi / LAN diagnostics for testing your own network.
 */
#pragma once
#include "view/view.h"
#include <apps/common/key_manager/key_manager.h>
#include <mooncake.h>
#include <memory>

class AppWifiTest : public mooncake::AppAbility {
public:
    AppWifiTest();
    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void refresh_link();
    bool ensure_connected();
    void run_scan();
    void run_ping();
    void run_lan();
    void run_ports();
    void render_now();

    std::unique_ptr<input::KeyManager> _key_manager;
    std::unique_ptr<view::WifiTestView> _view;
    view::WifiScene _scene{};

    uint32_t _last_poll  = 0;
    uint32_t _last_render = 0;
    bool _auto_scanned   = false;
    bool _wifi_was_off   = false;
};
