// Host test for the PowerManager current estimate: the sum is divided once, not per channel.
// Build: c++ -std=c++17 -I../src test_power_current.cpp && ./a.out
#include "IHardwareDriver.h"
#include "PowerManager.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <vector>

static uint32_t floorMa(double exact) { return exact >= 4294967295.0 ? UINT32_MAX : uint32_t(std::floor(exact + 1e-9)); }

int main()
{
    PowerManager pm;
    pm.setCurrentPerLedMa(32); // SK6812: 8 mA per channel
    std::vector<uint8_t> buf(800);
    for (int i = 0; i < 200; i++)
    {
        buf[i * 4] = 0x20; buf[i * 4 + 1] = 0x4D; buf[i * 4 + 2] = 0x0B; buf[i * 4 + 3] = 0x5E;
    }
    // Per-channel division reported 1000 mA here.
    assert(pm.calculateStripCurrent(buf.data(), 200, LedProtocol::SK6812, ColorOrder::GRBW) == floorMa(200 * 8.0 * 214 / 255));
    assert(pm.calculateStripCurrent(buf.data(), 200, LedProtocol::SK6812, ColorOrder::NONE) == floorMa(200 * 8.0 * 214 / 255));
    std::fill(buf.begin(), buf.end(), 1); // per-channel division reported 0 mA here
    assert(pm.calculateStripCurrent(buf.data(), 200, LedProtocol::SK6812, ColorOrder::GRBW) == 25);
    std::fill(buf.begin(), buf.end(), 255);
    assert(pm.calculateStripCurrent(buf.data(), 200, LedProtocol::SK6812, ColorOrder::GRBW) == 6400);
    std::fill(buf.begin(), buf.end(), 0);
    assert(pm.calculateStripCurrent(buf.data(), 200, LedProtocol::SK6812, ColorOrder::GRBW) == 0);
    assert(pm.calculateStripCurrent(nullptr, 5, LedProtocol::SK6812, ColorOrder::GRBW) == 0);

    // Explicit profile and hardware brightness, 3 to 5 bytes per pixel
    uint32_t seed = 42;
    auto rnd = [&seed]() { seed = seed * 1103515245u + 12345u; return uint8_t(seed >> 16); };
    for (int bpp = 3; bpp <= 5; bpp++)
        for (int hw : {255, 128, 1, 0})
        {
            const uint16_t ma[5] = {17, 23, 11, uint16_t(bpp >= 4 ? 19 : 0), uint16_t(bpp >= 5 ? 29 : 0)};
            const LedCurrentProfile profile(ma[0], ma[1], ma[2], ma[3], ma[4]);
            std::vector<uint8_t> px(300 * bpp);
            double exact = 0;
            for (size_t i = 0; i < px.size(); i++)
            {
                px[i] = rnd();
                exact += px[i] * double(ma[i % bpp]) * hw / 65025.0;
            }
            assert(pm.calculateTotalCurrent(px.data(), 300, bpp, hw, profile) == floorMa(exact));
        }

    // Configured profile: total and single pixel
    PowerManager q(5000);
    q.setLedProfile(LedCurrentProfile(20, 20, 20, 20));
    std::vector<uint8_t> px(400);
    double exact = 0;
    for (auto& v : px) { v = rnd(); exact += v * 20.0 * 200 / 65025.0; }
    assert(q.calculateTotalCurrent(px.data(), 100, 4, 200) == floorMa(exact));
    assert(q.calculatePixelCurrent(px[0], px[1], px[2], px[3], 0, 200) == floorMa((px[0] + px[1] + px[2] + px[3]) * 20.0 * 200 / 65025.0));

    // APA102: start frame, optional dummy LED, frames [E0|b5, B, G, R]
    q.setLedProfile(LedCurrentProfile(20, 18, 15));
    for (int dummy = 0; dummy <= 1; dummy++)
    {
        std::vector<uint8_t> frame(4 + 4 * dummy + 4 * 250 + 16, 0);
        double apa = 0;
        size_t o = 4 + 4 * dummy;
        for (int i = 0; i < 250; i++, o += 4)
        {
            const uint8_t b5 = rnd() % 32;
            frame[o] = 0xE0 | b5; frame[o + 1] = rnd(); frame[o + 2] = rnd(); frame[o + 3] = rnd();
            apa += (frame[o + 3] * 20.0 + frame[o + 2] * 18.0 + frame[o + 1] * 15.0) / 255.0 * b5 / 31.0;
        }
        assert(q.calculateStripCurrent(frame.data(), 250, LedProtocol::APA102, ColorOrder::BGR, dummy) == floorMa(apa));
    }

    // A sum beyond uint32_t saturates instead of wrapping
    std::vector<uint8_t> full(65535u * 5, 255);
    assert(pm.calculateTotalCurrent(full.data(), 65535, 5, 255, LedCurrentProfile(65535, 65535, 65535, 65535, 65535)) == UINT32_MAX);
    return 0;
}
