/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

/**
 * Live sensor web page: opens an open SoftAP "M5LIVE" (192.168.4.1) with a page
 * where each watch sensor can be switched on/off; the page polls /data for live values.
 */
namespace sensor_web {

inline constexpr uint32_t kSenAccel = 1u << 0;
inline constexpr uint32_t kSenGyro  = 1u << 1;
inline constexpr uint32_t kSenMic   = 1u << 2;
inline constexpr uint32_t kSenBat   = 1u << 3;
inline constexpr uint32_t kSenTouch = 1u << 4;
inline constexpr uint32_t kSenBtn   = 1u << 5;
inline constexpr uint32_t kSenTime  = 1u << 6;
inline constexpr uint32_t kSenAll   = 0x7Fu;

inline constexpr int kMicWavePoints = 64;
inline constexpr int kAudioRate     = 22050;  // streamed PCM rate (mic 44.1 kHz downsampled by 2)

struct LiveData {
    std::atomic<uint32_t> mask{0};
    std::atomic<uint32_t> seq{0};

    // Accelerometer: milli-g. Gyroscope: milli-deg/s.
    std::atomic<int32_t> ax{0}, ay{0}, az{0};
    std::atomic<int32_t> gx{0}, gy{0}, gz{0};

    // Microphone: dBFS * 10 (-1000..0), peak 0..1000, waveform -1000..1000.
    std::atomic<int32_t> mic_db{-1000};
    std::atomic<int32_t> mic_peak{0};
    std::atomic<int32_t> mic_wave[kMicWavePoints] = {};

    std::atomic<int32_t> bat_pct{0};
    std::atomic<int32_t> bat_chg{0};

    std::atomic<int32_t> touch_x{-1}, touch_y{-1}, touch_down{0};
    std::atomic<int32_t> btn_a{0}, btn_b{0};

    std::atomic<uint32_t> uptime_ms{0};
};

LiveData& data();

/** Starts the AP + HTTP server task (idempotent). Returns true when started. */
bool start();

/** Stops the AP + HTTP server (waits briefly for shutdown). */
void stop();

bool running();

/** True while a browser is connected to the live audio stream (/audio on port 81). */
bool audio_active();

/** Push raw PCM samples (already downsampled to kAudioRate) into the audio stream buffer. */
void push_audio(const int16_t* samples, size_t count);

}  // namespace sensor_web
