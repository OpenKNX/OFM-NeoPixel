/**
 * @file SnowfallEffect.h
 * @brief Snowflakes drift down every column of the matrix (2D) or along the strip (1D), with a growing snow cover
 *
 * Every flake falls at its own pace with a slight sway and a short trail; the snow cover grows at the floor for
 * about two minutes (real time) and glitters. Flakes follow from the effect time and fixed hashes, so a chain of
 * devices shows the same snowfall.
 *
 * Parameters:
 *   0 Speed            — time scale 1-255 (default: 128 = real time)
 *   1 Density          — flakes per 100 LEDs of a column 1-32 (default: 8)
 *   2 ColorMode        — 0=Weiß, 1=Eisblau, 2=Primärfarbe (default: 0)
 *   3 SnowCover        — snow cover at the floor (default: 1)
 *   4 Background       — night-blue background 0-255 (default: 0)
 *   5 ReverseDirection — flakes fall towards the other end (default: 0)
 *
 * @copyright Copyright (c) 2026 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "Effect.h"
#include "EffectSimTime.h"
#include "FastLEDMath.h"

class SnowfallEffect : public Effect
{
  public:
    const char* getName(const char* lang = nullptr) override
    {
        return EFFECT_NAME_DE_EN("Schneefall", "Snowfall");
    }

    const char* getDescription(const char* lang = nullptr) override
    {
        return EFFECT_DESC_DE_EN(
            "Schneeflocken rieseln in jeder Spalte herab, jede in ihrem eigenen Tempo, und am Boden wächst eine "
            "glitzernde Schneedecke. In Weiß leuchtet der Schnee mit Weißkanal in Kaltweiß.",
            "Snowflakes drift down every column, each at its own pace, and a glittering snow cover grows at the "
            "floor. In white the snow glows in cool white with a white channel.");
    }

    uint8_t getCapabilities() const override { return DIM_1D | DIM_2D; }
    uint8_t getParameterCount() const override { return 6; }

    const char* getParameterName(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return "Speed";
            case 1: return "Density";
            case 2: return "ColorMode";
            case 3: return "SnowCover";
            case 4: return "Background";
            case 5: return "ReverseDirection";
            default: return nullptr;
        }
    }

    const char* getParameterLabel(uint8_t index, const char* lang = "de") const
    {
        switch (index)
        {
            case 0: return PARAM_LABEL_DE_EN("Geschwindigkeit", "Speed");
            case 1: return PARAM_LABEL_DE_EN("Dichte", "Density");
            case 2: return PARAM_LABEL_DE_EN("Farbmodus", "Colour mode");
            case 3: return PARAM_LABEL_DE_EN("Schneedecke", "Snow cover");
            case 4: return PARAM_LABEL_DE_EN("Nachthimmel", "Night sky");
            case 5: return PARAM_LABEL_DE_EN("Richtung umkehren", "Reverse direction");
            default: return "";
        }
    }

    const char* getParameterDescription(uint8_t index, const char* lang = "de") const override
    {
        switch (index)
        {
            case 0: return PARAM_DESC_DE_EN("Zeitmaßstab (128 = Echtzeit).", "Time scale (128 = real time).");
            case 1: return PARAM_DESC_DE_EN("Flocken je 100 LEDs einer Spalte.", "Flakes per 100 LEDs of a column.");
            case 2: return PARAM_DESC_DE_EN("Weiß (Kaltweiß-Kanal, sonst aus RGB); Eisblau; Primärfarbe: die Segmentfarbe samt Weißkanälen.",
                                            "White (cool white channel, else from RGB); ice blue; primary colour: the segment colour with its white channels.");
            case 3: return PARAM_DESC_DE_EN("Am Boden wächst eine Schneedecke.", "A snow cover grows at the floor.");
            case 4: return PARAM_DESC_DE_EN("Helligkeit eines nachtblauen Hintergrunds (0 = dunkel).", "Level of a night-blue background (0 = dark).");
            case 5: return PARAM_DESC_DE_EN("Der Schnee fällt zum anderen Ende.", "The snow falls towards the other end.");
            default: return nullptr;
        }
    }

    ParameterType getParameterType(uint8_t index) const override
    {
        switch (index)
        {
            case 2: return ParameterType::PARAM_ENUM;
            case 3:
            case 5: return ParameterType::PARAM_BOOL;
            default: return ParameterType::PARAM_UINT8;
        }
    }

    uint8_t getEnumValueCount(uint8_t index) const override
    {
        switch (index)
        {
            case 2: return 3;
            default: return 0;
        }
    }

    const char* getEnumValueName(uint8_t index, uint8_t value) const override
    {
        if (index != 2) return nullptr;
        switch (value)
        {
            case 0: return "Weiß";
            case 1: return "Eisblau";
            case 2: return "Primärfarbe";
            default: return nullptr;
        }
    }

    uint32_t getParameterMin(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 1;
            case 1: return 1;
            default: return 0;
        }
    }

    uint32_t getParameterMax(uint8_t index) const override
    {
        switch (index)
        {
            case 1: return 32;
            case 2: return 2;
            case 3:
            case 5: return 1;
            default: return 255;
        }
    }

    uint32_t getParameterDefault(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 128;
            case 1: return 8;
            case 3: return 1;
            default: return 0;
        }
    }

    uint32_t getParameter(const Segment* segment, uint8_t index) const override
    {
        if (!segment) return 0;
        const auto& cfg = segment->getConfig();
        switch (index)
        {
            case 0: return cfg.speed;
            case 1: return cfg.option1;
            case 2: return cfg.mode;
            case 3: return cfg.feature1;
            case 4: return cfg.option2;
            case 5: return cfg.feature2;
            default: return 0;
        }
    }

    void setParameter(Segment* segment, uint8_t index, uint32_t value) override
    {
        if (!segment) return;
        auto& cfg = segment->getConfig();
        switch (index)
        {
            case 0: cfg.speed = static_cast<uint8_t>(value); break;
            case 1: cfg.option1 = static_cast<uint8_t>(value); break;
            case 2: cfg.mode = static_cast<uint8_t>(value); break;
            case 3: cfg.feature1 = value != 0; break;
            case 4: cfg.option2 = static_cast<uint8_t>(value); break;
            case 5: cfg.feature2 = value != 0; break;
            default: break;
        }
    }

    /** @brief Speed sets the rate of the effect time (128 = real time) */
    uint8_t timeScale(const Segment* segment) const override
    {
        const uint8_t speed = segment->getConfig().speed;
        return speed ? speed : 128;
    }

    void update(Segment* segment, uint32_t deltaTime) override { render(segment); }
    void update2D(Segment* segment, uint32_t deltaTime) override { render(segment); }

  private:
    static constexpr uint32_t COVER_MS = 120000; ///< the snow cover is complete after this effect time
    static constexpr uint32_t MAX_FLAKES = 64;   ///< flakes per column

    static EffectPixel snow(const EffectColumns& field, const EffectConfig& cfg, uint8_t level)
    {
        if (cfg.mode == 2) return field.primary(cfg, level);
        if (cfg.mode == 1)
        {
            EffectPixel p = field.coolWhite(FastLEDMath::scale8(level, 110));
            p.g = FastLEDMath::qadd8(p.g, FastLEDMath::scale8(level, 90));
            p.b = FastLEDMath::qadd8(p.b, FastLEDMath::scale8(level, 210));
            return p;
        }
        return field.coolWhite(level);
    }

    void render(Segment* segment)
    {
        if (!segment) return;
        const auto& cfg = segment->getConfig();
        const uint32_t t = segment->getEffectTime();

        EffectColumns field;
        segment->clear();
        if (!field.begin(segment, cfg.feature2)) return;

        const uint32_t height = field.height;
        const uint32_t density = cfg.option1 < 1 ? 1u : (cfg.option1 > 32 ? 32u : cfg.option1);
        uint32_t flakes = density * height / 100u;
        flakes = flakes < 1u ? 1u : (flakes > MAX_FLAKES ? MAX_FLAKES : flakes);

        EffectPixel sky;
        sky.r = static_cast<uint8_t>(cfg.option2 / 20u);
        sky.g = static_cast<uint8_t>(cfg.option2 / 12u);
        sky.b = static_cast<uint8_t>(cfg.option2 / 4u);

        // Snow cover: up to 6 % of the height, complete after COVER_MS
        const uint32_t coverMax256 = cfg.feature1 ? (height * 6u / 100u < 1u ? 1u : height * 6u / 100u) * 256u : 0u;
        const uint32_t cover256 = t >= COVER_MS ? coverMax256 : static_cast<uint32_t>(static_cast<uint64_t>(coverMax256) * t / COVER_MS);
        // Fall time over the whole height: 9..16 s for 205 LEDs, scaled with the height
        const uint32_t fallScale = height < 30u ? 30u : height;

        for (int32_t x = field.xFrom; x < field.xTo; x++)
        {
            // Cover of this column: 78..100 % of the common level, so the top is uneven
            const uint32_t colCover256 = cover256 * (200u + effectHash(static_cast<uint32_t>(x) + 0x5C0Fu) % 56u) / 255u;
            const int32_t coverTop = static_cast<int32_t>(colCover256 >> 8);
            for (int32_t h = 0; h < field.height; h++)
            {
                EffectPixel px = sky;
                if (h < coverTop || (h == coverTop && (colCover256 & 255u) != 0u))
                {
                    uint8_t level = h < coverTop ? 90 : static_cast<uint8_t>((colCover256 & 255u) * 90u / 255u);
                    // glitter: a few crystals light up for 0.4 s
                    if ((effectHash(static_cast<uint32_t>(x) * 7919u + static_cast<uint32_t>(h) * 104729u + t / 400u) & 31u) == 0u) level = 230;
                    px.add(snow(field, cfg, level));
                }
                field.plot(x, h, px);
            }

            for (uint32_t j = 0; j < flakes; j++)
            {
                const uint32_t seed = effectHash(static_cast<uint32_t>(x) * 131u + j * 7u + 3u);
                const uint32_t fall = (9000u + seed % 7000u) * fallScale / 205u;
                const uint32_t period = fall + (seed >> 12) % (fall / 2u + 1u); // a pause before the next flake of this slot
                const uint32_t local = t + (seed >> 3) % period;
                const uint32_t age = local % period;
                if (age >= fall) continue;
                const uint32_t look = effectHash(seed ^ ((local / period) * 2654435761u));

                // From 2 LEDs above the top to 1 LED below the floor, with a slow sway of up to one LED
                const int64_t travel256 = static_cast<int64_t>(height + 3u) * 256;
                int32_t pos256 = static_cast<int32_t>(static_cast<int64_t>(height + 2u) * 256 - travel256 * age / fall);
                pos256 += (static_cast<int32_t>(FastLEDMath::sin16(static_cast<uint16_t>(age * 24u + look))) - 32768) / 128;
                const int32_t lead = pos256 >> 8;
                if (lead < coverTop) continue; // landed in the cover

                const uint32_t bright = 140u + (look >> 24) % 116u;
                const uint32_t frac = static_cast<uint32_t>(pos256 & 255);
                // Head spread over two LEDs, a trail of two dimmer LEDs above it
                const uint8_t levels[4] = {
                    static_cast<uint8_t>(bright * (255u - frac) / 255u),
                    static_cast<uint8_t>(bright * frac / 255u + bright / 3u * (255u - frac) / 255u),
                    static_cast<uint8_t>(bright / 3u * frac / 255u + bright / 8u * (255u - frac) / 255u),
                    static_cast<uint8_t>(bright / 8u * frac / 255u),
                };
                for (int32_t i = 0; i < 4; i++)
                {
                    const int32_t h = lead + i;
                    if (levels[i] == 0 || h < coverTop || h >= field.height) continue;
                    EffectPixel px = sky;
                    px.add(snow(field, cfg, levels[i]));
                    field.plot(x, h, px);
                }
            }
        }
    }
};
