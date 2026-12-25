/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_sensors.h"
#include <icon_sensors.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace mooncake;

namespace {

inline int32_t to_milli(float v)
{
    return int32_t(lroundf(v * 1000.0f));
}

}  // namespace

AppSensors::AppSensors()
{
    setAppInfo().name = "Sensors";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_sensors);
}

void AppSensors::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppSensors::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    _key_manager = std::make_unique<input::KeyManager>();
    _view        = std::make_unique<view::SensorView>();

    _scene = {};
    _mic_buf.reserve(4096);
    _last_ui  = 0;
    _last_mic = 0;
    _last_bat = 0;

    _ap_ok           = sensor_web::start();
    _scene.ap_ok     = _ap_ok;
    _scene.stamp     = 1;
    build_scene(GetHAL().millis(), sensor_web::data().mask.load());
    _scene.stamp = 2;
}

void AppSensors::sample_mic(uint32_t now)
{
    // While a browser listens, capture back-to-back (no gaps); otherwise 50 ms every 70 ms for the meter.
    const bool streaming = sensor_web::audio_active();
    if (!streaming && now - _last_mic < 70) return;
    _last_mic = now;

    _mic_buf.clear();
    GetHAL().audioRecord(_mic_buf, 50, 30.0f);
    const int n = int(_mic_buf.size());
    if (n <= 0) return;

    int32_t peak  = 0;
    double sum_sq = 0.0;
    for (int16_t s : _mic_buf) {
        const int32_t a = s < 0 ? -int32_t(s) : int32_t(s);
        if (a > peak) peak = a;
        sum_sq += double(s) * double(s);
    }
    const float rms = std::sqrt(float(sum_sq / double(n)));
    float rms_n     = rms / 32768.0f;
    if (rms_n < 1e-5f) rms_n = 1e-5f;
    int32_t db10 = int32_t(lroundf(20.0f * std::log10(rms_n) * 10.0f));
    if (db10 < -1000) db10 = -1000;
    if (db10 > 0) db10 = 0;

    auto& d = sensor_web::data();
    d.mic_db.store(db10);
    d.mic_peak.store(int32_t(peak * 1000 / 32768));

    for (int i = 0; i < sensor_web::kMicWavePoints; ++i) {
        const int s0     = (i * n) / sensor_web::kMicWavePoints;
        const int s1     = std::max(s0 + 1, ((i + 1) * n) / sensor_web::kMicWavePoints);
        int32_t best     = 0;
        int32_t best_abs = -1;
        for (int j = s0; j < s1 && j < n; ++j) {
            const int32_t a = _mic_buf[j] < 0 ? -int32_t(_mic_buf[j]) : int32_t(_mic_buf[j]);
            if (a > best_abs) {
                best_abs = a;
                best     = _mic_buf[j];
            }
        }
        d.mic_wave[i].store(peak > 200 ? int32_t(best * 1000 / peak) : 0);
    }

    // Live audio stream: downsample 44.1 kHz -> kAudioRate (pair average) and queue for the page.
    if (sensor_web::audio_active()) {
        int16_t out[512];
        int n = 0;
        for (size_t i = 0; i + 1 < _mic_buf.size(); i += 2) {
            out[n++] = int16_t((int(_mic_buf[i]) + int(_mic_buf[i + 1])) / 2);
            if (n >= 512) {
                sensor_web::push_audio(out, size_t(n));
                n = 0;
            }
        }
        if (n > 0) sensor_web::push_audio(out, size_t(n));
    }
}

void AppSensors::add_line(const char* text, uint8_t style)
{
    if (_scene.line_count >= view::SensorMaxLines) return;
    std::snprintf(_scene.lines[_scene.line_count], sizeof(_scene.lines[0]), "%.23s", text);
    _scene.style[_scene.line_count] = style;
    ++_scene.line_count;
}

void AppSensors::build_scene(uint32_t now, uint32_t mask)
{
    (void)now;
    auto& d = sensor_web::data();
    _scene.line_count = 0;
    _scene.ap_ok      = _ap_ok;

    add_line("wifi M5LIVE", 2);
    add_line("open 192.168.4.1", 0);

    char b[64];
    if (mask & sensor_web::kSenAccel) {
        std::snprintf(b, sizeof(b), "a %.2f %.2f %.2f g", d.ax.load() / 1000.0f,
                      d.ay.load() / 1000.0f, d.az.load() / 1000.0f);
        add_line(b, 0);
    } else {
        add_line("accel off", 1);
    }
    if (mask & sensor_web::kSenGyro) {
        std::snprintf(b, sizeof(b), "g %.0f %.0f %.0f dps", d.gx.load() / 1000.0f,
                      d.gy.load() / 1000.0f, d.gz.load() / 1000.0f);
        add_line(b, 0);
    } else {
        add_line("gyro off", 1);
    }
    if (mask & sensor_web::kSenMic) {
        std::snprintf(b, sizeof(b), "mic %ld dB pk %ld pct", static_cast<long>(d.mic_db.load() / 10),
                      static_cast<long>(d.mic_peak.load() / 10));
        add_line(b, 0);
    } else {
        add_line("mic off", 1);
    }
    if (mask & sensor_web::kSenBat) {
        std::snprintf(b, sizeof(b), "bat %ld pct chg %s", static_cast<long>(d.bat_pct.load()),
                      d.bat_chg.load() ? "yes" : "no");
        add_line(b, 0);
    } else {
        add_line("bat off", 1);
    }
    if (mask & sensor_web::kSenTouch) {
        if (d.touch_down.load()) {
            std::snprintf(b, sizeof(b), "touch x%ld y%ld", static_cast<long>(d.touch_x.load()),
                          static_cast<long>(d.touch_y.load()));
        } else {
            std::snprintf(b, sizeof(b), "touch none");
        }
        add_line(b, 0);
    } else {
        add_line("touch off", 1);
    }
    if (mask & sensor_web::kSenBtn) {
        std::snprintf(b, sizeof(b), "btn A%s B%s", d.btn_a.load() ? " down" : " up",
                      d.btn_b.load() ? " down" : " up");
        add_line(b, 0);
    } else {
        add_line("btn off", 1);
    }

    _scene.stamp = _scene.stamp + 1;
}

void AppSensors::onRunning()
{
    if (_key_manager) {
        const auto ev = _key_manager->update();
        if (ev == input::KeyEvent::GoHome) {
            close();
            return;
        }
    }

    auto& d             = sensor_web::data();
    const uint32_t mask = d.mask.load();
    const uint32_t now  = GetHAL().millis();
    d.uptime_ms.store(now);
    d.seq.fetch_add(1);

    if (mask & (sensor_web::kSenAccel | sensor_web::kSenGyro)) {
        GetHAL().updateImuData();
        const auto imu = GetHAL().getImuData();
        if (mask & sensor_web::kSenAccel) {
            d.ax.store(to_milli(imu.accelX));
            d.ay.store(to_milli(imu.accelY));
            d.az.store(to_milli(imu.accelZ));
        }
        if (mask & sensor_web::kSenGyro) {
            d.gx.store(to_milli(imu.gyroX));
            d.gy.store(to_milli(imu.gyroY));
            d.gz.store(to_milli(imu.gyroZ));
        }
    }
    if (mask & sensor_web::kSenBat) {
        if (now - _last_bat >= 500) {
            _last_bat = now;
            d.bat_pct.store(int32_t(GetHAL().getBatteryLevel()));
            d.bat_chg.store(GetHAL().isBatteryCharging() ? 1 : 0);
        }
    }
    if (mask & sensor_web::kSenTouch) {
        const auto tp = GetHAL().getTouchPoint();
        d.touch_x.store(tp.num > 0 ? tp.x : -1);
        d.touch_y.store(tp.num > 0 ? tp.y : -1);
        d.touch_down.store(tp.num > 0 ? 1 : 0);
    }
    if (mask & sensor_web::kSenBtn) {
        d.btn_a.store(GetHAL().btnA.isPressed() ? 1 : 0);
        d.btn_b.store(GetHAL().btnB.isPressed() ? 1 : 0);
    }
    if ((mask & sensor_web::kSenMic) || sensor_web::audio_active()) {
        sample_mic(now);
    } else {
        d.mic_db.store(-1000);
        d.mic_peak.store(0);
        for (int i = 0; i < sensor_web::kMicWavePoints; ++i) {
            d.mic_wave[i].store(0);
        }
    }

    if (now - _last_heap >= 5000) {
        _last_heap = now;
        mclog::tagInfo(getAppInfo().name, "heap {} iheap {} minh {}",
                       esp_get_free_heap_size(),
                       heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                       heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
    }

    if (_view && now - _last_ui >= 100) {
        _last_ui = now;
        build_scene(now, mask);
        _view->update(_scene);
    }
}

void AppSensors::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    sensor_web::stop();
    _key_manager.reset();
    _view.reset();
    GetHAL().invalidateMooncakeFrame();
}
