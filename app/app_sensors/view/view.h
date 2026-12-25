/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "sensor_scene.h"
#include <array>
#include <cstdint>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <vector>

namespace view {

class SensorView {
public:
    SensorView();
    void update(const SensorScene& scene);

private:
    static constexpr int16_t StripRows = 16;

    void render(const SensorScene& scene);

    bool _drawn_valid     = false;
    uint32_t _drawn_stamp = 0;

    const mcui::render::DisplayCaps _caps;
    std::vector<uint16_t> _strip;
    std::array<mcui::render::DrawCmd, SensorSceneCommands> _commands{};
    std::array<mcui::render::DrawCmd, SensorSceneCommands> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace view
