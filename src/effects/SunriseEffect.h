/**
 * @file SunriseEffect.h
 * @brief Sky from night through dawn to warm daylight with a rising sun, over the matrix (2D) or along the strip (1D)
 *
 * The horizon glows first in deep red, the glow climbs and turns orange and golden while the sun rises in the
 * middle of the matrix, and the end is warm white on the white channel. Sunset runs the same way back; the
 * endless mode repeats rise, day, set and night. The picture follows from the effect time, which starts at 0 when
 * the effect is selected or the segment is switched on.
 *
 * Parameters:
 *   0 Duration         — minutes from night to day 1-120 (default: 15)
 *   1 Mode             — 0=Sonnenaufgang, 1=Sonnenuntergang, 2=Endlos (default: 0)
 *   2 ShowSun          — draw the sun (default: 1)
 *   3 ReverseDirection — horizon at the other end (default: 0)
 *
 * @copyright Copyright (c) 2026 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "Effect.h"
#include "EffectSimTime.h"
#include "FastLEDMath.h"

class SunriseEffect : public Effect
{
  public:
    const char* getName(const char* lang = nullptr) override
    {
        return EFFECT_NAME_DE_EN("Sonnenaufgang", "Sunrise");
    }

    const char* getDescription(const char* lang = nullptr) override
    {
        return EFFECT_DESC_DE_EN(
            "Der Himmel geht von Nacht über Morgenrot in warmes Tageslicht über, in der Mitte steigt die Sonne auf. "
            "Der Ablauf startet beim Einschalten und bei der Effektwahl. Mit Weißkanal endet er in Warmweiß.",
            "The sky turns from night through dawn into warm daylight while the sun rises in the middle. The sequence "
            "starts when the segment is switched on or the effect is selected. With a white channel it ends in warm white.");
    }

    uint8_t getCapabilities() const override { return DIM_1D | DIM_2D; }
    uint8_t getParameterCount() const override { return 4; }

    const char* getParameterName(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return "Duration";
            case 1: return "Mode";
            case 2: return "ShowSun";
            case 3: return "ReverseDirection";
            default: return nullptr;
        }
    }

    const char* getParameterLabel(uint8_t index, const char* lang = "de") const
    {
        switch (index)
        {
            case 0: return PARAM_LABEL_DE_EN("Dauer (Minuten)", "Duration (minutes)");
            case 1: return PARAM_LABEL_DE_EN("Ablauf", "Sequence");
            case 2: return PARAM_LABEL_DE_EN("Sonne zeigen", "Show sun");
            case 3: return PARAM_LABEL_DE_EN("Richtung umkehren", "Reverse direction");
            default: return "";
        }
    }

    const char* getParameterDescription(uint8_t index, const char* lang = "de") const override
    {
        switch (index)
        {
            case 0: return PARAM_DESC_DE_EN("Minuten von Nacht bis Tag. In einer Effektkette auf allen Geräten gleich einstellen, ebenso den Ablauf.",
                                            "Minutes from night to day. In an effect chain set the same on all devices, the sequence as well.");
            case 1: return PARAM_DESC_DE_EN("Sonnenaufgang: endet hell; Sonnenuntergang: endet dunkel; Endlos: Aufgang, Tag, Untergang und Nacht im Wechsel.",
                                            "Sunrise: ends bright; sunset: ends dark; endless: rise, day, set and night in turn.");
            case 2: return PARAM_DESC_DE_EN("Sonnenscheibe in der Mitte zeichnen.", "Draw the sun disc in the middle.");
            case 3: return PARAM_DESC_DE_EN("Horizont am anderen Ende.", "Horizon at the other end.");
            default: return nullptr;
        }
    }

    ParameterType getParameterType(uint8_t index) const override
    {
        switch (index)
        {
            case 1: return ParameterType::PARAM_ENUM;
            case 2:
            case 3: return ParameterType::PARAM_BOOL;
            default: return ParameterType::PARAM_UINT8;
        }
    }

    uint8_t getEnumValueCount(uint8_t index) const override
    {
        switch (index)
        {
            case 1: return 3;
            default: return 0;
        }
    }

    const char* getEnumValueName(uint8_t index, uint8_t value) const override
    {
        if (index != 1) return nullptr;
        switch (value)
        {
            case 0: return "Sonnenaufgang";
            case 1: return "Sonnenuntergang";
            case 2: return "Endlos";
            default: return nullptr;
        }
    }

    uint32_t getParameterMin(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 1;
            default: return 0;
        }
    }

    uint32_t getParameterMax(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 120;
            case 1: return 2;
            default: return 1;
        }
    }

    uint32_t getParameterDefault(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 15;
            case 2: return 1;
            default: return 0;
        }
    }

    uint32_t getParameter(const Segment* segment, uint8_t index) const override
    {
        if (!segment) return 0;
        const auto& cfg = segment->getConfig();
        switch (index)
        {
            case 0: return cfg.option1;
            case 1: return cfg.mode;
            case 2: return cfg.feature1;
            case 3: return cfg.feature2;
            default: return 0;
        }
    }

    void setParameter(Segment* segment, uint8_t index, uint32_t value) override
    {
        if (!segment) return;
        auto& cfg = segment->getConfig();
        switch (index)
        {
            case 0: cfg.option1 = static_cast<uint8_t>(value); break;
            case 1: cfg.mode = static_cast<uint8_t>(value); break;
            case 2: cfg.feature1 = value != 0; break;
            case 3: cfg.feature2 = value != 0; break;
            default: break;
        }
    }

    /**
     * @brief Real time; sunrise and sunset stop the effect time at 2^31 ms (24.8 days), so the time never wraps
     *        and the sequence does not restart on its own
     * @note Not at the end of the duration: an Effektkette slave with another duration or sequence follows the master's time.
     */
    uint8_t timeScale(const Segment* segment) const override
    {
        if (segment->getConfig().mode == 2) return 128;
        return segment->getEffectTime() >= 0x80000000u ? 0 : 128;
    }

    void update(Segment* segment, uint32_t deltaTime) override { render(segment); }
    void update2D(Segment* segment, uint32_t deltaTime) override { render(segment); }

  private:
    /** @brief Sky colour at one step: RGB and white (warm white channel, mixed from RGB without one) */
    struct Sky
    {
        uint8_t r, g, b, w;
    };

    struct Key
    {
        uint8_t at; ///< sky phase 0..255
        Sky horizon;
        Sky zenith;
    };

    static constexpr uint8_t KEYS = 6;

    static uint8_t mix(uint8_t a, uint8_t b, uint32_t f) // f 0..256
    {
        return static_cast<uint8_t>((a * (256u - f) + b * f) >> 8);
    }

    static Sky mix(const Sky& a, const Sky& b, uint32_t f)
    {
        return {mix(a.r, b.r, f), mix(a.g, b.g, f), mix(a.b, b.b, f), mix(a.w, b.w, f)};
    }

    static EffectPixel toPixel(const EffectColumns& field, const Sky& s)
    {
        EffectPixel p;
        p.r = s.r;
        p.g = s.g;
        p.b = s.b;
        if (s.w) p.add(field.warmWhite(s.w));
        return p;
    }

    /** @brief Sky phase 0 (night) .. 65535 (day) at the effect time */
    static uint32_t skyPhase(uint32_t t, uint8_t mode, uint32_t durationMs)
    {
        uint64_t at = t;
        if (mode == 2)
        {
            // rise, day (half the duration), set, night (half the duration)
            const uint64_t cycle = 3ull * durationMs;
            at %= cycle;
            if (at < durationMs) return static_cast<uint32_t>(at * 65535u / durationMs);
            if (at < durationMs + durationMs / 2u) return 65535u;
            at -= durationMs + durationMs / 2u;
            if (at < durationMs) return 65535u - static_cast<uint32_t>(at * 65535u / durationMs);
            return 0;
        }
        const uint32_t rise = at >= durationMs ? 65535u : static_cast<uint32_t>(at * 65535u / durationMs);
        return mode == 1 ? 65535u - rise : rise;
    }

    void render(Segment* segment)
    {
        if (!segment) return;
        const auto& cfg = segment->getConfig();

        EffectColumns field;
        segment->clear();
        if (!field.begin(segment, cfg.feature2)) return;

        static constexpr Key keys[KEYS] = {
            {0, {0, 0, 0, 0}, {0, 0, 0, 0}},               // night
            {40, {35, 3, 6, 0}, {2, 1, 10, 0}},            // first red at the horizon
            {90, {140, 28, 4, 0}, {14, 6, 34, 0}},         // dawn
            {140, {200, 70, 10, 0}, {45, 30, 65, 0}},      // orange; the sky stays below the sun
            {200, {210, 110, 30, 40}, {110, 80, 70, 20}},  // golden
            {255, {90, 45, 12, 255}, {90, 45, 12, 255}},   // warm daylight, the sun merges into it
        };

        const uint8_t minutes = cfg.option1 < 1 ? 1 : (cfg.option1 > 120 ? 120 : cfg.option1);
        const uint32_t phase = skyPhase(segment->getEffectTime(), cfg.mode > 2 ? 0 : cfg.mode, minutes * 60000u);
        const uint32_t p8 = phase >> 8;

        uint8_t k = 0;
        while (k < KEYS - 2 && p8 >= keys[k + 1].at) k++;
        const uint32_t span = (keys[k + 1].at - keys[k].at) * 256u;
        uint32_t f = (phase - keys[k].at * 256u) * 256u / span;
        f = f > 256u ? 256u : f;
        const Sky horizon = mix(keys[k].horizon, keys[k + 1].horizon, f);
        const Sky zenith = mix(keys[k].zenith, keys[k + 1].zenith, f);

        // The horizon colour climbs: a quarter of the height at night, the whole height at day
        const uint32_t spread = 64u + p8;
        const uint32_t top = field.height > 1 ? field.height - 1u : 1u;

        // Sun: rises from below the floor to 55 % of the height between sky phase 70 and 255
        const int32_t radius = field.height / 14u < 2u ? 2 : static_cast<int32_t>(field.height / 14u);
        const bool sun = cfg.feature1 && p8 > 70u;
        uint32_t sunStep = sun ? (phase - 70u * 256u) * 255u / (185u * 256u) : 0u; // reaches 256 at phase 65535
        sunStep = sunStep > 255u ? 255u : sunStep;
        const int32_t sunH4 = static_cast<int32_t>(-radius * 4 + static_cast<int32_t>(sunStep) * (static_cast<int32_t>(field.height) * 11 / 5 + radius * 4) / 255);
        const Sky sunSky = {255, mix(110, 200, sunStep), mix(10, 110, sunStep), static_cast<uint8_t>(64u + sunStep * 3u / 4u)};
        const EffectPixel sunPx = toPixel(field, sunSky);
        // Column spacing in quarter LEDs: tall narrow columns stand far apart (same shape rule as Fireworks)
        uint32_t column4 = static_cast<uint32_t>(field.height) * 8u / (5u * field.width);
        column4 = column4 < 4u ? 4u : column4;
        const int64_t inner2 = static_cast<int64_t>(radius) * radius * 16;
        const int64_t edge2 = static_cast<int64_t>(radius + 1) * (radius + 1) * 16;
        const int64_t glow2 = static_cast<int64_t>(radius) * radius * 16 * 9; // glow out to 3 radii

        for (uint16_t h = 0; h < field.height; h++)
        {
            const uint32_t g = static_cast<uint32_t>(h) * 255u / top;
            uint32_t m = g * 256u / spread;
            m = m > 256u ? 256u : m;
            const EffectPixel sky = toPixel(field, mix(horizon, zenith, m));
            const int64_t dy = static_cast<int64_t>(h) * 4 + 2 - sunH4;
            for (uint16_t x = field.xFrom; x < field.xTo; x++)
            {
                EffectPixel px = sky;
                if (sun && dy * dy < glow2)
                {
                    const int64_t dx = (static_cast<int64_t>(x) * 2 + 1 - field.width) * static_cast<int64_t>(column4) / 2;
                    const int64_t d2 = dx * dx + dy * dy;
                    uint8_t level = 0;
                    if (d2 <= inner2) level = 255;
                    else if (d2 < edge2) level = static_cast<uint8_t>(55 + (edge2 - d2) * 200 / (edge2 - inner2));
                    else if (d2 < glow2)
                    {
                        const uint32_t q = static_cast<uint32_t>((glow2 - d2) * 255 / (glow2 - edge2));
                        level = static_cast<uint8_t>(q * q / (255u * 4u)); // soft glow, up to a quarter
                    }
                    if (level) px.add(sunPx.scaled(level));
                }
                field.plot(x, h, px);
            }
        }
    }
};
