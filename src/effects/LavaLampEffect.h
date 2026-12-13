/**
 * @file LavaLampEffect.h
 * @brief Soft blobs rise and sink slowly and merge where they meet, in every column of the matrix (2D) or along the strip (1D)
 *
 * Every column carries its own blobs; a blob moves up and down on a slow wave and breathes in size. The blobs
 * form one field (polynomial falloff, no division per LED): where the field is high the blob colour shows, its
 * core glows hotter, elsewhere the dark liquid. On a tall narrow matrix a blob reaches the neighbour columns only
 * a little. Positions follow from the effect time alone.
 *
 * Parameters:
 *   0 Speed     — time scale 1-255 (default: 128 = real time)
 *   1 BlobCount — blobs per column 1-6 (default: 3)
 *   2 BlobSize  — size 1-255 (default: 128)
 *   3 ColorMode — 0=Lava, 1=Primärfarbe, 2=Ozean, 3=Bunt (default: 0)
 *
 * @copyright Copyright (c) 2026 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "Effect.h"
#include "EffectSimTime.h"
#include "FastLEDMath.h"

class LavaLampEffect : public Effect
{
  public:
    const char* getName(const char* lang = nullptr) override
    {
        return EFFECT_NAME_DE_EN("Lavalampe", "Lava Lamp");
    }

    const char* getDescription(const char* lang = nullptr) override
    {
        return EFFECT_DESC_DE_EN(
            "Weiche Blasen steigen langsam auf und sinken wieder ab, wo sie sich treffen, fließen sie ineinander. "
            "Jede Spalte hat eigene Blasen. Mit Weißkanal glüht der Kern der Blasen in Weiß.",
            "Soft blobs rise slowly and sink again, and where they meet they flow into each other. Every column has "
            "its own blobs. With a white channel the core of the blobs glows in white.");
    }

    uint8_t getCapabilities() const override { return DIM_1D | DIM_2D; }
    uint8_t getParameterCount() const override { return 4; }

    const char* getParameterName(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return "Speed";
            case 1: return "BlobCount";
            case 2: return "BlobSize";
            case 3: return "ColorMode";
            default: return nullptr;
        }
    }

    const char* getParameterLabel(uint8_t index, const char* lang = "de") const
    {
        switch (index)
        {
            case 0: return PARAM_LABEL_DE_EN("Geschwindigkeit", "Speed");
            case 1: return PARAM_LABEL_DE_EN("Blasen je Spalte", "Blobs per column");
            case 2: return PARAM_LABEL_DE_EN("Blasengröße", "Blob size");
            case 3: return PARAM_LABEL_DE_EN("Farbmodus", "Colour mode");
            default: return "";
        }
    }

    const char* getParameterDescription(uint8_t index, const char* lang = "de") const override
    {
        switch (index)
        {
            case 0: return PARAM_DESC_DE_EN("Zeitmaßstab (128 = Echtzeit).", "Time scale (128 = real time).");
            case 1: return PARAM_DESC_DE_EN("Blasen in jeder Spalte (1D: auf dem Streifen).", "Blobs in every column (1D: on the strip).");
            case 2: return PARAM_DESC_DE_EN("Größe der Blasen im Verhältnis zur Höhe.", "Size of the blobs relative to the height.");
            case 3: return PARAM_DESC_DE_EN("Lava: orange Blasen in dunkelroter Flüssigkeit; Primärfarbe: die Segmentfarbe samt Weißkanälen; Ozean: türkis in Blau; Bunt: jede Blase eine langsam wechselnde Farbe.",
                                            "Lava: orange blobs in dark red liquid; primary colour: the segment colour with its white channels; ocean: turquoise in blue; colourful: each blob a slowly changing colour.");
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
            case 0: return "Lava";
            case 1: return "Primärfarbe";
            case 2: return "Ozean";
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
            case 1: return 6; // MAX_BLOBS
            case 3: return 3;
            default: return 255;
        }
    }

    uint32_t getParameterDefault(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 128;
            case 1: return 3;
            case 2: return 128;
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
    static constexpr uint8_t MAX_BLOBS = 6;
    static constexpr int32_t REACH = 2;       ///< neighbour columns a blob may reach on each side
    static constexpr int32_t MAX_RADIUS4 = 512; ///< 128 LEDs: keeps the reciprocal of r² at 64 or more

    /** @brief One blob as seen from the current column (quarter LEDs) */
    struct Near
    {
        int32_t y4;
        uint32_t dx2;
        int32_t r4;
        uint32_t inv; ///< 2^24 / r²
        uint8_t hue;
    };

    static EffectPixel blend(const EffectPixel& a, const EffectPixel& b, uint8_t f)
    {
        EffectPixel p;
        p.r = FastLEDMath::lerp8by8(a.r, b.r, f);
        p.g = FastLEDMath::lerp8by8(a.g, b.g, f);
        p.b = FastLEDMath::lerp8by8(a.b, b.b, f);
        p.ww = FastLEDMath::lerp8by8(a.ww, b.ww, f);
        p.cw = FastLEDMath::lerp8by8(a.cw, b.cw, f);
        return p;
    }

    static EffectPixel rgb(uint8_t r, uint8_t g, uint8_t b)
    {
        EffectPixel p;
        p.r = r;
        p.g = g;
        p.b = b;
        return p;
    }

    static EffectPixel hsv(uint8_t h, uint8_t s)
    {
        const uint32_t c = FastLEDMath::hsv2rgb_rainbow(h, s, 255);
        return rgb((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF);
    }

    void render(Segment* segment)
    {
        if (!segment) return;
        const auto& cfg = segment->getConfig();
        const uint32_t t = segment->getEffectTime();

        EffectColumns field;
        segment->clear();
        if (!field.begin(segment, false)) return;

        const uint8_t blobs = cfg.option1 < 1 ? 1 : (cfg.option1 > MAX_BLOBS ? MAX_BLOBS : cfg.option1);
        const uint32_t size = cfg.option2 ? cfg.option2 : 1u;
        const int32_t height4 = static_cast<int32_t>(field.height) * 4;
        // Base radius 3..13 % of the height, at least 1.5 LEDs
        int32_t base4 = static_cast<int32_t>(static_cast<uint32_t>(height4) * (3u + size * 10u / 255u) / 100u);
        base4 = base4 < 6 ? 6 : (base4 > MAX_RADIUS4 * 2 / 3 ? MAX_RADIUS4 * 2 / 3 : base4);
        // Column spacing in quarter LEDs (same shape rule as Fireworks): far apart on a tall narrow matrix
        int32_t column4 = static_cast<int32_t>(static_cast<uint32_t>(field.height) * 8u / (5u * field.width));
        column4 = column4 < 4 ? 4 : column4;
        const int32_t sway4 = field.width > 1 ? column4 / 4 : 0; // sideways sway, none with a single column

        // Colours of liquid, blob and core
        EffectPixel liquid, blob, core;
        switch (cfg.mode)
        {
            case 1:
                liquid = field.primary(cfg, 24);
                blob = field.primary(cfg, 255);
                core = blob;
                break;
            case 2:
                liquid = rgb(0, 4, 22);
                blob = rgb(0, 150, 140);
                core = rgb(70, 230, 210);
                break;
            case 3:
                liquid = rgb(12, 0, 18);
                break;
            default:
                liquid = rgb(28, 1, 9);
                blob = rgb(255, 55, 0);
                core = rgb(255, 140, 15);
                break;
        }

        Near near[(2 * REACH + 1) * MAX_BLOBS];
        for (int32_t x = field.xFrom; x < field.xTo; x++)
        {
            // Blobs of this and the neighbour columns that reach into this column
            uint8_t n = 0;
            const int32_t centreX4 = x * column4 + column4 / 2;
            for (int32_t c = x - REACH; c <= x + REACH; c++)
            {
                if (c < 0 || c >= field.width) continue;
                for (uint8_t j = 0; j < blobs; j++)
                {
                    const uint32_t seed = effectHash(static_cast<uint32_t>(c) * 0x9E3779B1u + j * 0x85EBCA77u + 0x1A7Au);
                    const uint32_t period = 22000u + seed % 28000u; // 22..50 s for one rise and fall
                    const uint16_t ph = static_cast<uint16_t>((t % period) * 65536u / period + (seed >> 16));
                    const int32_t s1 = static_cast<int32_t>(FastLEDMath::sin16(ph)) - 32768;
                    const int32_t s2 = static_cast<int32_t>(FastLEDMath::sin16(static_cast<uint16_t>(ph * 2u + seed))) - 32768;
                    const int32_t s3 = static_cast<int32_t>(FastLEDMath::sin16(static_cast<uint16_t>(ph * 3u + (seed >> 8)))) - 32768;
                    // radius 80..119 % of the base, breathing by +-14 %
                    int32_t r4 = base4 * static_cast<int32_t>(80u + (seed >> 24) % 40u) / 100;
                    r4 += r4 * s3 / (32768 * 7);
                    r4 = r4 < 4 ? 4 : (r4 > MAX_RADIUS4 ? MAX_RADIUS4 : r4);
                    const int32_t bx4 = c * column4 + column4 / 2 +
                                        (static_cast<int32_t>(FastLEDMath::sin16(static_cast<uint16_t>(ph + 16384u + (seed & 0x3FFFu)))) - 32768) * sway4 / 32768;
                    const int32_t dx4 = centreX4 - bx4;
                    if (dx4 >= r4 || -dx4 >= r4) continue;
                    // vertical travel: most of the height, a second harmonic makes the motion uneven
                    const int32_t amp4 = (height4 / 2 - r4 / 2) * 9 / 10;
                    Near& b = near[n++];
                    // int64: amp4 exceeds 65538 above about 36500 LEDs on a strip, times +-32767 would leave int32
                    b.y4 = height4 / 2 + static_cast<int32_t>(static_cast<int64_t>(amp4) * (s1 * 6 / 7 + s2 / 7) / 32768);
                    b.dx2 = static_cast<uint32_t>(dx4 * dx4);
                    b.r4 = r4;
                    b.inv = (1u << 24) / static_cast<uint32_t>(r4 * r4);
                    b.hue = static_cast<uint8_t>((seed >> 8) + t / 400u);
                }
            }

            for (int32_t h = 0; h < field.height; h++)
            {
                uint32_t sum = 0, strongest = 0;
                uint8_t hue = 0;
                for (uint8_t i = 0; i < n; i++)
                {
                    const Near& b = near[i];
                    const int32_t dy4 = h * 4 + 2 - b.y4;
                    if (dy4 >= b.r4 || -dy4 >= b.r4) continue;
                    const uint32_t q = ((b.dx2 + static_cast<uint32_t>(dy4 * dy4)) * b.inv) >> 16; // 256 * d^2 / r^2
                    if (q >= 256u) continue;
                    const uint32_t c = (256u - q) * (256u - q) >> 8; // 0..256
                    sum += c;
                    if (c > strongest)
                    {
                        strongest = c;
                        hue = b.hue;
                    }
                }

                EffectPixel px = liquid;
                if (sum >= 48u)
                {
                    if (cfg.mode == 3)
                    {
                        blob = hsv(hue, 255);
                        core = hsv(hue, 150);
                    }
                    if (sum < 80u) px = blend(liquid, blob, static_cast<uint8_t>((sum - 48u) * 8u));
                    else
                    {
                        const uint32_t heat = (sum - 80u) * 3u / 2u;
                        const uint8_t hot = static_cast<uint8_t>(heat > 255u ? 255u : heat);
                        px = blend(blob, core, hot);
                        const uint8_t glow = static_cast<uint8_t>(hot / 4u);
                        if (cfg.mode == 0) px.add(field.warmWhite(glow));
                        else if (cfg.mode == 2) px.add(field.coolWhite(glow));
                        else px.add(field.white(glow));
                    }
                }
                field.plot(x, h, px);
            }
        }
    }
};
