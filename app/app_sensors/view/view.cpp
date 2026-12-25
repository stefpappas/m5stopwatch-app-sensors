/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"
#include <hal/hal.h>

namespace {

constexpr auto BackgroundColor = mcui::render::Color::FromHex(0x05070c);

}  // namespace

namespace view {

SensorView::SensorView()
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

void SensorView::update(const SensorScene& scene)
{
    if (GetHAL().refreshMooncakeFrameIfNeeded(_compositor)) {
        _drawn_valid = false;
    }
    if (!_drawn_valid || _drawn_stamp != scene.stamp) {
        render(scene);
        _drawn_stamp = scene.stamp;
        _drawn_valid = true;
    }
}

void SensorView::render(const SensorScene& scene)
{
    const mcui::render::Rect screen{0, 0, _caps.width, _caps.height};
    _list.Clear();
    mcui::render::Canvas canvas(_list, screen);
    draw_sensor_scene(canvas, screen, scene);
    _compositor.RenderFrame(_list);
}

}  // namespace view
