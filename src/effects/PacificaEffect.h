/**
 * @file PacificaEffect.h
 * @brief Calm ocean waves: four layered wave fields in blue and turquoise with white crests
 *
 * Independent implementation inspired by the appearance of the FastLED/WLED "Pacifica" effect.
 * Every pixel follows from its position and the effect time alone (integer sine layers), so the
 * waves run on as one field over the whole matrix (2D) or along the strip (1D).
 *
 * Parameters:
 *   0 Speed     — time scale 1-255 (default: 128 = real time)
 *   1 WaveSize  — wave length 1-255 (default: 128; larger = longer waves)
 *   2 Foam      — white crests 0-255 (default: 96)
 *   3 ColorMode — 0=Pazifik, 1=Lagune, 2=Primärfarbe (default: 0)
 *
 * @copyright Copyright (c) 2026 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "Effect.h"
#include "EffectSimTime.h"
#include "FastLEDMath.h"

class PacificaEffect : public Effect
{
  private:

    /// One wave layer: wave numbers along the column (ky) and across the columns (kx) in 1/65536 turns per LED
    /// at wave size 128, travel in 1/65536 turns per ms, amplitude breathing period
    struct Layer
    {
        int32_t ky, kx;
        int32_t travel;
        uint16_t breathMs;
    };
    static constexpr uint8_t LAYERS = 4;

    struct Stop
    {
        uint8_t at, r, g, b;
    };

    static void palette(uint8_t mode, uint8_t v, uint8_t& r, uint8_t& g, uint8_t& b)
    {
        static constexpr Stop ocean[] = {{0, 0, 2, 8},       {60, 0, 10, 40},     {120, 0, 40, 90},   {170, 0, 90, 130},
                                         {210, 20, 150, 170}, {240, 80, 210, 200}, {255, 170, 240, 235}};
        static constexpr Stop lagoon[] = {{0, 0, 6, 6},        {60, 0, 30, 30},     {120, 0, 80, 70},   {170, 10, 140, 110},
                                          {210, 40, 190, 150}, {240, 110, 230, 190}, {255, 190, 250, 230}};
        const Stop* stops = mode == 1 ? lagoon : ocean;
        uint8_t i = 1;
        while (i < 6 && v > stops[i].at) i++;
        const Stop& lo = stops[i - 1];
        const Stop& hi = stops[i];
        const uint8_t f = static_cast<uint8_t>((v - lo.at) * 255u / (hi.at - lo.at));
        r = FastLEDMath::lerp8by8(lo.r, hi.r, f);
        g = FastLEDMath::lerp8by8(lo.g, hi.g, f);
        b = FastLEDMath::lerp8by8(lo.b, hi.b, f);
    }

  public:
    const char* getName(const char* lang = nullptr) override
    {
        return EFFECT_NAME_DE_EN("Pacifica", "Pacifica");
    }

    const char* getDescription(const char* lang = nullptr) override
    {
        return EFFECT_DESC_DE_EN(
            "Ruhige Meereswellen: vier überlagerte Wellenschichten in Blau und Türkis mit weißen Schaumkronen. Auf einer "
            "Matrix laufen die Wellen auch quer über die Spalten. Mit Weißkanal kommen die Schaumkronen aus Weiß.",
            "Calm ocean waves: four layered wave fields in blue and turquoise with white crests. On a matrix the waves "
            "also run across the columns. With a white channel the crests use it.");
    }

    uint8_t getCapabilities() const override { return DIM_1D | DIM_2D; }
    uint8_t getParameterCount() const override { return 4; }

    const char* getParameterName(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return "Speed";
            case 1: return "WaveSize";
            case 2: return "Foam";
            case 3: return "ColorMode";
            default: return nullptr;
        }
    }

    const char* getParameterLabel(uint8_t index, const char* lang = "de") const
    {
        switch (index)
        {
            case 0: return PARAM_LABEL_DE_EN("Geschwindigkeit", "Speed");
            case 1: return PARAM_LABEL_DE_EN("Wellengröße", "Wave size");
            case 2: return PARAM_LABEL_DE_EN("Schaumkronen", "Foam");
            case 3: return PARAM_LABEL_DE_EN("Farbmodus", "Colour mode");
            default: return "";
        }
    }

    const char* getParameterDescription(uint8_t index, const char* lang = "de") const override
    {
        switch (index)
        {
            case 0: return PARAM_DESC_DE_EN("Zeitmaßstab (128 = Echtzeit).", "Time scale (128 = real time).");
            case 1: return PARAM_DESC_DE_EN("Länge der Wellen (größer = längere Wellen).", "Length of the waves (larger = longer waves).");
            case 2: return PARAM_DESC_DE_EN("Menge der weißen Schaumkronen (0 = keine).", "Amount of white crests (0 = none).");
            case 3: return PARAM_DESC_DE_EN("Pazifik: Blau und Türkis; Lagune: Türkis und Grün; Primärfarbe: Wellen in der Segmentfarbe samt Weißkanälen.",
                                            "Pacific: blue and turquoise; lagoon: turquoise and green; primary colour: waves in the segment colour with its white channels.");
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
        if (index == 3) return 3;
        return 0;
    }

    const char* getEnumValueName(uint8_t index, uint8_t value) const override
    {
        if (index != 3) return nullptr;
        switch (value)
        {
            case 0: return "Pazifik";
            case 1: return "Lagune";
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
            case 3: return 2;
            default: return 255;
        }
    }

    uint32_t getParameterDefault(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 128;
            case 1: return 128;
            case 2: return 96;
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
    void render(Segment* segment)
    {
        if (!segment) return;
        const auto& cfg = segment->getConfig();
        const uint32_t t = segment->getEffectTime();

        EffectColumns field;
        segment->clear(); // LEDs of the segment outside the matrix stay dark
        if (!field.begin(segment, false)) return;

        static constexpr Layer layers[LAYERS] = {
            {65536 / 48, 65536 / 80, 6, 23000},   // long swell
            {-65536 / 31, 65536 / 57, -9, 17000}, // against it
            {65536 / 73, -65536 / 43, 5, 31000},  // slow, across
            {65536 / 23, 65536 / 97, 13, 11000},  // ripples
        };
        // 1..127 maps to 12..126 so the shortest layer (23 LEDs at 128) keeps at least 2 LEDs per wave
        const uint32_t setting = cfg.option1 ? cfg.option1 : 1u;
        const uint32_t waveSize = setting >= 128u ? setting : 12u + (setting - 1u) * 115u / 127u;
        const uint8_t foam = cfg.option2;

        // Columns are a few LEDs apart in wave terms, so tall narrow columns differ from their neighbours
        uint32_t across256 = field.is1D ? 256u : (static_cast<uint32_t>(field.height) * 128u) / field.width;
        across256 = across256 < 256u ? 256u : (across256 > 4096u ? 4096u : across256);

        uint32_t ky[LAYERS], kx[LAYERS], phase[LAYERS];
        uint8_t amp[LAYERS];
        for (uint8_t i = 0; i < LAYERS; i++)
        {
            ky[i] = static_cast<uint32_t>(layers[i].ky * 128 / static_cast<int32_t>(waveSize));
            kx[i] = static_cast<uint32_t>(layers[i].kx * 128 / static_cast<int32_t>(waveSize) * static_cast<int32_t>(across256) / 256);
            phase[i] = t * static_cast<uint32_t>(layers[i].travel); // wraps modulo 2^32, a multiple of one turn
            amp[i] = static_cast<uint8_t>(150u + (FastLEDMath::sin8(static_cast<uint8_t>((t % layers[i].breathMs) * 256u / layers[i].breathMs)) * 105u >> 8));
        }

        const uint8_t foamFrom = static_cast<uint8_t>(255u - foam / 2u); // level where white crests start
        for (uint16_t x = field.xFrom; x < field.xTo; x++)
        {
            for (uint16_t h = 0; h < field.height; h++)
            {
                uint32_t level = 0;
                uint8_t ripple = 0;
                for (uint8_t i = 0; i < LAYERS; i++)
                {
                    const uint16_t arg = static_cast<uint16_t>(h * ky[i] + x * kx[i] + phase[i]);
                    const uint8_t w = static_cast<uint8_t>(FastLEDMath::sin16(arg) >> 8);
                    level += static_cast<uint32_t>(FastLEDMath::scale8(w, w)) * amp[i]; // squared: crests stand out
                    if (i == LAYERS - 1) ripple = w;
                }
                // Level to palette: a deep blue floor, most of the field mid blue, the top percent turquoise
                const uint32_t u = level >> 10; // 0..252, median about 72
                const uint32_t mapped = u < 100u ? 40u + u * 6u / 5u : 160u + (u - 100u) * 3u / 4u;
                const uint8_t v = static_cast<uint8_t>(mapped > 255u ? 255u : mapped);

                EffectPixel px;
                if (cfg.mode == 2)
                    px = field.primary(cfg, v);
                else
                    palette(cfg.mode, v, px.r, px.g, px.b);

                // White crests: high level, sharpened by the ripple layer; on the white channel when the strip has one
                if (foam && v > foamFrom)
                {
                    uint32_t white = static_cast<uint32_t>(v - foamFrom) * 255u / (256u - foamFrom);
                    if (ripple > 230) white += (ripple - 230u) * 4u;
                    px.add(field.white(FastLEDMath::scale8(white > 255u ? 255u : static_cast<uint8_t>(white), foam)));
                }
                field.plot(x, h, px);
            }
        }
    }
};
