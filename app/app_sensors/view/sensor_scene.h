/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <UiMontserrat24.h>
#include <UiMontserrat28.h>
#include <mooncake_ui/render/canvas.h>

namespace view {

inline constexpr int SensorSceneCommands = 40;
inline constexpr int SensorMaxLines      = 8;

struct SensorScene {
    uint32_t stamp = 0;
    bool ap_ok     = false;
    char lines[SensorMaxLines][24] = {};
    uint8_t style[SensorMaxLines]  = {};
    int line_count                 = 0;
};

inline void draw_sensor_scene(mcui::render::Canvas& canvas, const mcui::render::Rect& screen,
                              const SensorScene& sc)
{
    using namespace mcui::render;

    constexpr auto Bg     = Color::FromHex(0x05070c);
    constexpr auto Text   = Color::FromHex(0xe6edf5);
    constexpr auto Dim    = Color::FromHex(0x7c8ea3);
    constexpr auto Accent = Color::FromHex(0x38bdf8);
    constexpr auto Good   = Color::FromHex(0x46c08a);
    constexpr auto Bad    = Color::FromHex(0xfb7185);

    const int cx = screen.x + screen.width / 2;
    canvas.FillRect(1, screen, Bg);
    uint32_t cmd = 2;

    const auto ctext = [&](int center_x, int top_y, const char* s, const BitmapFont& font,
                           Color color) {
        const auto sz = font.MeasureText(s, std::strlen(s));
        canvas.Text(cmd++, {int16_t(center_x - sz.width / 2), int16_t(top_y)}, s, font, color);
    };

    const auto style_color = [&](uint8_t st) -> Color {
        switch (st) {
            case 1: return Dim;
            case 2: return Accent;
            case 3: return Good;
            case 4: return Bad;
            default: return Text;
        }
    };

    ctext(cx, 30, "Sensors", UiMontserrat28, Text);

    const int pw = 168, ph = 32, py = 80;
    canvas.RoundRect(cmd++, {int16_t(cx - pw / 2), int16_t(py), int16_t(pw), int16_t(ph)},
                     ph / 2, sc.ap_ok ? Color::FromHex(0x1b4a3a) : Color::FromHex(0x121a22), 1,
                     sc.ap_ok ? Good : Bad);
    ctext(cx, py + ph / 2 - UiMontserrat24.line_height / 2, sc.ap_ok ? "LIVE" : "starting...",
          UiMontserrat24, sc.ap_ok ? Text : Bad);

    for (int i = 0; i < sc.line_count && i < SensorMaxLines; ++i) {
        const int16_t y = int16_t(126 + i * 35);
        canvas.Text(cmd++, {84, y}, sc.lines[i], UiMontserrat24, style_color(sc.style[i]));
    }
}

}  // namespace view
