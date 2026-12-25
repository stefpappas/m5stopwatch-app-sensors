/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "view/view.h"
#include "sensor_web.h"
#include <apps/common/key_manager/key_manager.h>
#include <mooncake.h>
#include <memory>
#include <vector>
#include <esp_heap_caps.h>

/**
 * Live Sensors app: opens an open SoftAP "M5LIVE" (http://192.168.4.1) with a web
 * page where accelerometer / gyroscope / microphone / battery / touch / buttons /
 * uptime can be switched on and off and are streamed live to the phone.
 */
class AppSensors : public mooncake::AppAbility {
public:
    AppSensors();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void sample_mic(uint32_t now);
    void build_scene(uint32_t now, uint32_t mask);
    void add_line(const char* text, uint8_t style);

    std::unique_ptr<input::KeyManager> _key_manager;
    std::unique_ptr<view::SensorView> _view;
    view::SensorScene _scene;

    std::vector<int16_t> _mic_buf;
    bool _ap_ok         = false;
    uint32_t _last_ui   = 0;
    uint32_t _last_mic  = 0;
    uint32_t _last_bat  = 0;
    uint32_t _last_heap = 0;
};
