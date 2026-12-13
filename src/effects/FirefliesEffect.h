/**
 * @file FirefliesEffect.h
 * @brief Fireflies glow up, fade out and light up again a little further on, over the matrix (2D) or along the strip (1D)
 *
 * Every firefly owns a band of its column and flashes every few seconds at a point inside that band, drifting
 * slowly while it glows. Position, flash and colour follow from the effect time and fixed hashes, no per-frame state.
 *
 * Parameters:
 *   0 Speed     — time scale 1-255 (default: 128 = real time)
 *   1 Count     — fireflies 1-64 (default: 32)
 *   2 GlowSize  — glow radius in LEDs 1-8 (default: 3)
 *   3 ColorMode — 0=Gelbgrün, 1=Primärfarbe, 2=Warmweiß, 3=Bunt (default: 0)
 *
 * @copyright Copyright (c) 2026 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "Effect.h"
#include "EffectSimTime.h"
#include "FastLEDMath.h"

class FirefliesEffect : public Effect
{
  public:
    const char* getName(const char* lang = nullptr) override
    {
        return EFFECT_NAME_DE_EN("Glühwürmchen", "Fireflies");
    }

    const char* getDescription(const char* lang = nullptr) override
    {
        return EFFECT_DESC_DE_EN(
            "Glühwürmchen leuchten auf, verglimmen und erscheinen ein Stück weiter wieder. Jedes bleibt in seinem "
            "Bereich der Spalte, so verteilen sie sich über die ganze Matrix. In Gelbgrün leuchtet der Kern mit Weißkanal heller.",
            "Fireflies glow up, fade out and appear again a little further on. Each one stays in its part of the "
            "column, so they spread over the whole matrix. In yellow-green the core glows brighter with a white channel.");
    }

    uint8_t getCapabilities() const override { return DIM_1D | DIM_2D; }
    uint8_t getParameterCount() const override { return 4; }

    const char* getParameterName(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return "Speed";
            case 1: return "Count";
            case 2: return "GlowSize";
            case 3: return "ColorMode";
            default: return nullptr;
        }
    }

    const char* getParameterLabel(uint8_t index, const char* lang = "de") const
    {
        switch (index)
        {
            case 0: return PARAM_LABEL_DE_EN("Geschwindigkeit", "Speed");
            case 1: return PARAM_LABEL_DE_EN("Anzahl", "Count");
            case 2: return PARAM_LABEL_DE_EN("Leuchtgröße", "Glow size");
            case 3: return PARAM_LABEL_DE_EN("Farbmodus", "Colour mode");
            default: return "";
        }
    }

    const char* getParameterDescription(uint8_t index, const char* lang = "de") const override
    {
        switch (index)
        {
            case 0: return PARAM_DESC_DE_EN("Zeitmaßstab (128 = Echtzeit).", "Time scale (128 = real time).");
            case 1: return PARAM_DESC_DE_EN("Glühwürmchen auf der ganzen Fläche.", "Fireflies on the whole area.");
            case 2: return PARAM_DESC_DE_EN("Radius des Leuchtens in LEDs.", "Radius of the glow in LEDs.");
            case 3: return PARAM_DESC_DE_EN("Gelbgrün wie echte Glühwürmchen; Primärfarbe: die Segmentfarbe samt Weißkanälen; Warmweiß; Bunt: jedes Aufleuchten eine Farbe.",
                                            "Yellow-green like real fireflies; primary colour: the segment colour with its white channels; warm white; colourful: one colour per flash.");
            default: return nullptr;
        }
    }

    ParameterType getParameterType(uint8_t index) const override
    {
        switch (index)
        {
            case 3: return ParameterType::PARAM_ENUM;
            default: return ParameterType::PARAM_UINT8;
        }
    }

    uint8_t getEnumValueCount(uint8_t index) const override
    {
        switch (index)
        {
            case 3: return 4;
            default: return 0;
        }
    }

    const char* getEnumValueName(uint8_t index, uint8_t value) const override
    {
        if (index != 3) return nullptr;
        switch (value)
        {
            case 0: return "Gelbgrün";
            case 1: return "Primärfarbe";
            case 2: return "Warmweiß";
            case 3: return "Bunt";
            default: return nullptr;
        }
    }

    uint32_t getParameterMin(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 1;
            case 1: return 1;
            case 2: return 1;
            default: return 0;
        }
    }

    uint32_t getParameterMax(uint8_t index) const override
    {
        switch (index)
        {
            case 1: return 64;
            case 2: return 8;
            case 3: return 3;
            default: return 255;
        }
    }

    uint32_t getParameterDefault(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 128;
            case 1: return 32;
            case 2: return 3;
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
            case 2: return cfg.option2;
            case 3: return cfg.mode;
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
            case 2: cfg.option2 = static_cast<uint8_t>(value); break;
            case 3: cfg.mode = static_cast<uint8_t>(value); break;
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
    static EffectPixel color(const EffectColumns& field, const EffectConfig& cfg, uint32_t seed)
    {
        EffectPixel p;
        if (cfg.mode == 1) return field.primary(cfg, 255);
        if (cfg.mode == 2) return field.warmWhite(255);
        const uint8_t hue = cfg.mode == 3 ? static_cast<uint8_t>(seed >> 24) : static_cast<uint8_t>(70u + (seed >> 27)); // 70..85: yellow-green
        const uint32_t rgb = FastLEDMath::hsv2rgb_rainbow(hue, cfg.mode == 3 ? 200 : 235, 255);
        p.r = (rgb >> 16) & 0xFF;
        p.g = (rgb >> 8) & 0xFF;
        p.b = rgb & 0xFF;
        return p;
    }

    void render(Segment* segment)
    {
        if (!segment) return;
        const auto& cfg = segment->getConfig();
        const uint32_t t = segment->getEffectTime();

        EffectColumns field;
        segment->clear();
        if (!field.begin(segment, false)) return;

        const uint32_t count = cfg.option1 < 1 ? 1u : (cfg.option1 > 64 ? 64u : cfg.option1);
        const int32_t radius = cfg.option2 < 1 ? 1 : (cfg.option2 > 8 ? 8 : cfg.option2);
        const uint32_t perColumn = (count + field.width - 1u) / field.width;
        const uint32_t band256 = static_cast<uint32_t>(field.height) * 256u / perColumn; // height of one firefly's band
        // Columns of a tall narrow matrix stand far apart: the glow reaches a neighbour column only on a squarer matrix
        uint32_t column256 = static_cast<uint32_t>(field.height) * 256u * 2u / (5u * field.width);
        column256 = column256 < 256u ? 256u : column256;
        const int32_t reach256 = (radius + 1) * 256;
        const uint32_t reach2 = static_cast<uint32_t>(reach256) * static_cast<uint32_t>(reach256);

        for (uint32_t k = 0; k < count; k++)
        {
            // Fewer fireflies than columns: spread over all columns; otherwise each column gets its share of bands,
            // the band order shifted per column so a partly filled last round leaves no empty strip across the matrix
            const uint32_t column = count >= field.width ? k % field.width : k * field.width / count;
            const uint32_t band = count >= field.width ? (k / field.width + column) % perColumn : 0u;
            const uint32_t period = 3500u + effectHash(k * 13u + 1u) % 4000u;
            const uint32_t local = t + effectHash(k * 13u + 2u) % period;
            const uint32_t age = local % period;
            const uint32_t seed = effectHash((k << 22) ^ ((local / period) * 2654435761u));
            const uint32_t flashMs = 900u + seed % 900u;
            if (age >= flashMs) continue; // dark between two flashes

            // Quick rise, slow fade
            const uint32_t rise = flashMs / 4u;
            uint32_t env;
            if (age < rise) env = age * 255u / rise;
            else
            {
                const uint32_t f = (flashMs - age) * 255u / (flashMs - rise);
                env = f * f / 255u;
            }

            // A point in the middle 80 % of the band, drifting up to 2 LEDs per second while it glows
            const int32_t inBand = static_cast<int32_t>(band256 / 10u + (seed >> 8) % (band256 * 8u / 10u + 1u));
            const int32_t drift = static_cast<int32_t>((seed >> 18) & 0x3FFu) - 512; // 1/256 LED per second
            const int32_t pos256 = static_cast<int32_t>(band * band256) + inBand + static_cast<int32_t>(age) * drift / 1000;

            const EffectPixel base = color(field, cfg, seed);
            const int32_t centre = pos256 >> 8;
            const int32_t columnsAround = static_cast<int32_t>(static_cast<uint32_t>(reach256) / column256);
            for (int32_t dx = -columnsAround; dx <= columnsAround; dx++)
            {
                const int32_t x = static_cast<int32_t>(column) + dx;
                if (x < field.xFrom || x >= field.xTo) continue;
                const uint32_t dx256 = static_cast<uint32_t>(dx < 0 ? -dx : dx) * column256;
                for (int32_t i = -radius - 1; i <= radius + 1; i++)
                {
                    const int32_t h = centre + i;
                    const int32_t dy = h * 256 + 128 - pos256;
                    const uint32_t dy256 = static_cast<uint32_t>(dy < 0 ? -dy : dy);
                    if (dy256 >= static_cast<uint32_t>(reach256) || dx256 >= static_cast<uint32_t>(reach256)) continue;
                    const uint32_t d2 = dy256 * dy256 + dx256 * dx256;
                    if (d2 >= reach2) continue;
                    const uint32_t f = (reach2 - d2) / (reach2 / 255u + 1u); // 0..254, quadratic falloff
                    const uint8_t level = static_cast<uint8_t>(env * (f * f / 255u) / 255u);
                    if (level == 0) continue;
                    EffectPixel px = base.scaled(level);
                    if (cfg.mode == 0 && field.whites != 0 && level > 160) px.add(field.warmWhite(static_cast<uint8_t>((level - 160u) / 3u)));
                    field.plot(x, h, px);
                }
            }
        }
    }
};
