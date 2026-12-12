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

    // SPI strips: the driver decodes its frames; levels x 5-bit brightness / 31, LEDs it does not decode are dark
    struct LevelDriver : IHardwareDriver
    {
        std::vector<uint8_t> levels; // 4 bytes per LED: R, G, B, scale31 (scale 0xFF = not decoded)
        bool init() override { return true; }
        bool setPixel(uint16_t, uint8_t, uint8_t, uint8_t) override { return true; }
        bool setPixel(uint16_t, uint8_t, uint8_t, uint8_t, uint8_t) override { return true; }
        bool setPixel(uint16_t, uint8_t, uint8_t, uint8_t, uint8_t, uint8_t) override { return true; }
        bool show() override { return true; }
        bool isBusy() override { return false; }
        void clear() override {}
        uint16_t getLedCount() const override { return uint16_t(levels.size() / 4); }
        LedProtocol getProtocol() const override { return LedProtocol::APA102; }
        DriverCapabilities getCapabilities() const override { return DriverCapabilities(); }
        uint8_t* getBuffer() override { return nullptr; }
        size_t getBufferSize() const override { return 0; }
        bool isInitialized() const override { return true; }
        DriverImplementation getDriverType() const override { return DriverImplementation::HARDWARE_SPI; }
        PhysicalStripConfig* createDefaultConfig() const override { return nullptr; }
        bool applyConfig(const PhysicalStripConfig*) override { return true; }
        bool getLedLevels(uint16_t i, uint8_t* rgb, uint8_t& scale31) const override
        {
            scale31 = 31;
            if (levels[i * 4 + 3] == 0xFF) return false;
            rgb[0] = levels[i * 4]; rgb[1] = levels[i * 4 + 1]; rgb[2] = levels[i * 4 + 2];
            scale31 = levels[i * 4 + 3];
            return true;
        }
    } drv;
    PowerManager s;
    s.setCurrentPerLedMa(60); // APA102: 20 mA per channel
    double spi = 0;
    for (int i = 0; i < 250; i++)
    {
        const uint8_t r = rnd(), g = rnd(), b = rnd(), b5 = (i % 7 == 0) ? 0xFF : rnd() % 32;
        drv.levels.insert(drv.levels.end(), {r, g, b, b5});
        if (b5 != 0xFF) spi += (r + g + b) * 20.0 / 255.0 * b5 / 31.0;
    }
    assert(s.calculateDriverCurrent(drv, 250, LedProtocol::APA102) == floorMa(spi));
    drv.levels.assign(4 * 10, 0);
    for (int i = 0; i < 10; i++) { drv.levels[i * 4] = drv.levels[i * 4 + 1] = drv.levels[i * 4 + 2] = 255; drv.levels[i * 4 + 3] = 31; }
    assert(s.calculateDriverCurrent(drv, 10, LedProtocol::APA102) == 600);

    // Maximum current = the measured current of a fully driven frame, for every serial protocol and color order
    PowerManager table; // no ETS value: per-protocol table
    for (const PowerManager* m : {&pm, &table})
    for (int p = int(LedProtocol::WS2812); p <= int(LedProtocol::FW1906); p++)
        for (int o = int(ColorOrder::NONE); o <= int(ColorOrder::WRGB); o++)
        {
            const LedProtocol proto = LedProtocol(p);
            const ColorOrder order = ColorOrder(o);
            const uint16_t n = 205;
            std::vector<uint8_t> frame(ProtocolHelper::getSerialPrefixBytes(proto) + size_t(n) * ProtocolHelper::getBytesPerLed(proto), 255);
            assert(m->maxStripCurrent(n, proto, order) == m->calculateStripCurrent(frame.data(), n, proto, order));
            assert(m->maxStripCurrent(0, proto, order) == 0);
        }
    PowerManager w;
    w.setCurrentPerLedMa(32);
    assert(w.maxStripCurrent(205, LedProtocol::SK6812, ColorOrder::GRBW) == 6560);
    assert(w.maxStripCurrent(205, LedProtocol::WS2812B, ColorOrder::GRB) == 205 * 30); // 32 mA split over 3 channels: 10 each
    drv.levels.assign(4 * 10, 0);
    for (int i = 0; i < 10; i++) { drv.levels[i * 4] = drv.levels[i * 4 + 1] = drv.levels[i * 4 + 2] = 255; drv.levels[i * 4 + 3] = 31; }
    assert(s.maxDriverCurrent(10, LedProtocol::APA102) == s.calculateDriverCurrent(drv, 10, LedProtocol::APA102));

    // A sum beyond uint32_t saturates instead of wrapping
    std::vector<uint8_t> full(65535u * 5, 255);
    assert(pm.calculateTotalCurrent(full.data(), 65535, 5, 255, LedCurrentProfile(65535, 65535, 65535, 65535, 65535)) == UINT32_MAX);
    return 0;
}
