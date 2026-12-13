/**
 * @file BouncingBallsEffect.h
 * @brief Balls bouncing with gravity in every matrix column (2D) or along the strip (1D)
 *
 * Independent implementation inspired by the appearance of WLED's Bouncing Balls.
 * Every ball is launched from the floor, loses height with each bounce, rests and is launched again.
 * Position and colour follow from the effect time alone (closed-form flights), no per-frame state.
 *
 * Parameters:
 *   0 Speed            — time scale 1-255 (default: 128 = real time)
 *   1 BallCount        — balls per column 1-8 (default: 3)
 *   2 BallSize         — ball length in LEDs 1-16 (default: 3)
 *   3 ColorMode        — 0=Bunt, 1=Primärfarbe, 2=Farbe je Wurf (default: 0)
 *   4 ReverseDirection — floor at the other end (default: 0)
 *
 * @copyright Copyright (c) 2026 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "Effect.h"
#include "EffectSimTime.h"
#include "FastLEDMath.h"
#include <math.h>

class BouncingBallsEffect : public Effect
{
  private:

    static constexpr uint32_t REST_MS = 600; ///< rest on the floor before the next launch

    /** @brief Height of the ball's lower edge above the floor (LEDs) at the effect time; round = launch number */
    static float ballHeight(uint32_t id, uint32_t timeMs, float top, uint32_t& round)
    {
        const float restitution = 0.80f + 0.15f * effectHashUnit(id * 4u + 1u);
        const float firstFlight = 2200.0f + 900.0f * effectHashUnit(id * 4u + 2u); // ms up and down to the top
        const float logRest = logf(restitution);

        // Flight k lasts firstFlight * r^k and peaks at top * r^2k; a launch ends below half an LED
        uint32_t flights = 0;
        if (top >= 0.5f) flights = static_cast<uint32_t>(logf(0.5f / top) / (2.0f * logRest)) + 1u;
        const float flightsMs = firstFlight * (1.0f - powf(restitution, static_cast<float>(flights))) / (1.0f - restitution);
        const float cycle = flightsMs + static_cast<float>(REST_MS);
        const uint32_t cycleMs = static_cast<uint32_t>(cycle);
        const uint32_t local = timeMs + static_cast<uint32_t>(effectHashUnit(id * 4u + 3u) * cycle);
        round = local / cycleMs;

        const float tau = static_cast<float>(local % cycleMs);
        if (flights == 0 || tau >= flightsMs) return 0.0f; // resting

        // Flight index from the geometric sum firstFlight * (1 - r^k) / (1 - r) <= tau
        const float rest = 1.0f - tau * (1.0f - restitution) / firstFlight;
        int32_t k = rest > 0.0f ? static_cast<int32_t>(logf(rest) / logRest) : static_cast<int32_t>(flights) - 1;
        if (k < 0) k = 0;
        if (k > static_cast<int32_t>(flights) - 1) k = static_cast<int32_t>(flights) - 1;
        const float rk = powf(restitution, static_cast<float>(k));
        const float flight = firstFlight * rk;
        float p = (tau - firstFlight * (1.0f - rk) / (1.0f - restitution)) / flight;
        if (p < 0.0f) p = 0.0f;
        if (p > 1.0f) p = 1.0f;
        return 4.0f * top * rk * rk * p * (1.0f - p); // parabola from the floor to the peak and back
    }

  public:
    const char* getName(const char* lang = nullptr) override
    {
        return EFFECT_NAME_DE_EN("Hüpfende Bälle", "Bouncing Balls");
    }

    const char* getDescription(const char* lang = nullptr) override
    {
        return EFFECT_DESC_DE_EN(
            "Bälle hüpfen mit Schwerkraft und verlieren bei jedem Aufprall an Höhe, dann starten sie neu. Auf einer "
            "Matrix hat jede Spalte eigene Bälle, auf einem Streifen hüpfen sie entlang des Streifens.",
            "Balls bounce with gravity and lose height at every impact, then start again. On a matrix every column "
            "has its own balls, on a strip they bounce along the strip.");
    }

    uint8_t getCapabilities() const override { return DIM_1D | DIM_2D; }
    uint8_t getParameterCount() const override { return 5; }

    const char* getParameterName(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return "Speed";
            case 1: return "BallCount";
            case 2: return "BallSize";
            case 3: return "ColorMode";
            case 4: return "ReverseDirection";
            default: return nullptr;
        }
    }

    const char* getParameterLabel(uint8_t index, const char* lang = "de") const
    {
        switch (index)
        {
            case 0: return PARAM_LABEL_DE_EN("Geschwindigkeit", "Speed");
            case 1: return PARAM_LABEL_DE_EN("Bälle je Spalte", "Balls per column");
            case 2: return PARAM_LABEL_DE_EN("Ballgröße (LEDs)", "Ball size (LEDs)");
            case 3: return PARAM_LABEL_DE_EN("Farbmodus", "Colour mode");
            case 4: return PARAM_LABEL_DE_EN("Richtung umkehren", "Reverse direction");
            default: return "";
        }
    }

    const char* getParameterDescription(uint8_t index, const char* lang = "de") const override
    {
        switch (index)
        {
            case 0: return PARAM_DESC_DE_EN("Zeitmaßstab (128 = Echtzeit).", "Time scale (128 = real time).");
            case 1: return PARAM_DESC_DE_EN("Anzahl der Bälle je Spalte bzw. auf dem Streifen.", "Number of balls per column or on the strip.");
            case 2: return PARAM_DESC_DE_EN("Länge eines Balls in LEDs.", "Length of a ball in LEDs.");
            case 3: return PARAM_DESC_DE_EN("Bunt: jeder Ball eine eigene Farbe; Primärfarbe: die Segmentfarbe samt Weißkanälen; Farbe je Wurf: neue Farbe bei jedem Start.",
                                            "Colourful: every ball its own colour; primary colour: the segment colour with its white channels; colour per launch: a new colour at every start.");
            case 4: return PARAM_DESC_DE_EN("Boden am anderen Ende des Streifens bzw. der Spalte.", "Floor at the other end of the strip or column.");
            default: return nullptr;
        }
    }

    ParameterType getParameterType(uint8_t index) const override
    {
        switch (index)
        {
            case 3: return ParameterType::PARAM_ENUM;
            case 4: return ParameterType::PARAM_BOOL;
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
            case 0: return "Bunt";
            case 1: return "Primärfarbe";
            case 2: return "Farbe je Wurf";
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
            case 1: return 8;
            case 2: return 16;
            case 3: return 2;
            case 4: return 1;
            default: return 255;
        }
    }

    uint32_t getParameterDefault(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 128;
            case 1: return 3;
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
            case 4: return cfg.feature1;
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
            case 4: cfg.feature1 = value != 0; break;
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
        const uint32_t timeMs = segment->getEffectTime();

        EffectColumns field;
        segment->clear();
        if (!field.begin(segment, cfg.feature1)) return;

        const uint8_t balls = cfg.option1 < 1 ? 1 : (cfg.option1 > 8 ? 8 : cfg.option1);
        uint16_t size = cfg.option2 < 1 ? 1 : (cfg.option2 > 16 ? 16 : cfg.option2);
        if (size >= field.height) size = static_cast<uint16_t>(field.height - 1);
        const float top = static_cast<float>(field.height - size); // lower edge at the top of the column

        for (uint16_t x = field.xFrom; x < field.xTo; x++)
        {
            for (uint8_t b = 0; b < balls; b++)
            {
                const uint32_t id = static_cast<uint32_t>(x) * 16u + b;
                uint32_t round = 0;
                const float bottom = ballHeight(id, timeMs, top, round);

                EffectPixel color;
                if (cfg.mode == 1)
                    color = field.primary(cfg, 255); // with the white channels of the segment colour
                else
                {
                    const uint8_t hue = static_cast<uint8_t>(cfg.mode == 2 ? effectHash(id * 977u + round) : effectHash(id * 131u + 7u));
                    const uint32_t rgb = FastLEDMath::hsv2rgb_rainbow(hue, 255, 255);
                    color.r = (rgb >> 16) & 0xFF;
                    color.g = (rgb >> 8) & 0xFF;
                    color.b = rgb & 0xFF;
                }

                // Smooth motion: the end LEDs get the share of the ball they cover
                const int32_t first = static_cast<int32_t>(bottom);
                const float fracBottom = bottom - static_cast<float>(first);
                for (uint16_t i = 0; i <= size; i++)
                {
                    float cover = 1.0f;
                    if (i == 0) cover = 1.0f - fracBottom;
                    else if (i == size) cover = fracBottom;
                    if (cover <= 0.0f) continue;
                    field.plot(x, first + i, color.scaled(static_cast<uint8_t>(cover * 255.0f)));
                }
            }
        }
    }
};
