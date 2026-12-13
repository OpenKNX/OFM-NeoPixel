/**
 * @file FireworksEffect.h
 * @brief Rockets rise and burst into falling sparks, across the whole matrix (2D) or along the strip (1D)
 *
 * Independent implementation inspired by the appearance of WLED's Fireworks Starburst.
 * Every rocket slot repeats launch, burst and burn-out with values hashed from the slot and the launch
 * number; positions follow from the effect time alone, no per-frame state. On a matrix the sparks spread
 * over the neighbouring columns (horizontal spread scaled to the matrix shape).
 *
 * Parameters:
 *   0 Speed            — time scale 1-255 (default: 128 = real time)
 *   1 Rockets          — rockets at the same time 1-8 (default: 4)
 *   2 Sparks           — sparks per burst 8-48 (default: 32)
 *   3 ColorMode        — 0=Bunt, 1=Primärfarbe, 2=Gold, 3=Mehrfarbig (default: 0)
 *   4 ReverseDirection — rockets start at the other end (default: 0)
 *
 * @copyright Copyright (c) 2026 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "Effect.h"
#include "EffectSimTime.h"
#include "FastLEDMath.h"

class FireworksEffect : public Effect
{
  private:

    static constexpr uint32_t SLOT_MS = 3400;      ///< shortest launch period of a rocket slot
    static constexpr float SPARK_DRAG_MS = 300.0f; ///< sparks slow down with this time constant
    static constexpr uint32_t WHITE_MS = 150;      ///< a spark starts white-hot

    struct Burst
    {
        uint32_t seed;
        int32_t column;
        float height;     ///< burst height above the floor (LEDs)
        uint32_t riseMs;  ///< rocket flight
        uint32_t lifeMs;  ///< spark burn time
        uint8_t hue;
    };

    /** @brief Nearest integer, also below zero */
    static int32_t nearest(float v) { return v >= 0.0f ? static_cast<int32_t>(v + 0.5f) : -static_cast<int32_t>(0.5f - v); }

    static void spark(const EffectColumns& field, const Burst& burst, uint8_t index, uint8_t count, float ageMs,
                      float radius, float spreadX, float& outX, float& outH)
    {
        const uint32_t s = effectHash(burst.seed + index * 0x9E37u);
        const uint16_t angle = static_cast<uint16_t>(static_cast<uint32_t>(index) * 65536u / count + (s & 0x1FFFu) - 0x1000u);
        const float speed = 0.55f + 0.45f * static_cast<float>((s >> 16) & 0xFFu) / 255.0f;
        const float cosA = (static_cast<float>(FastLEDMath::sin16(static_cast<uint16_t>(angle + 16384u))) - 32768.0f) / 32768.0f;
        const float sinA = (static_cast<float>(FastLEDMath::sin16(angle)) - 32768.0f) / 32768.0f;
        const float life = static_cast<float>(burst.lifeMs);
        const float travel = ageMs / (ageMs + SPARK_DRAG_MS) * (life + SPARK_DRAG_MS) / life; // 0..1 at burn-out
        const float progress = ageMs / life;
        outX = field.width == 1 ? 0.0f : static_cast<float>(burst.column) + cosA * radius * speed * travel * spreadX;
        outH = burst.height + sinA * radius * speed * travel - 0.35f * radius * progress * progress; // gravity sag
    }

    static EffectPixel sparkColor(const EffectColumns& field, const EffectConfig& cfg, const Burst& burst, uint8_t index,
                                  uint8_t count, uint32_t ageMs, uint8_t level)
    {
        EffectPixel color;
        if (cfg.mode == 1)
            color = field.primary(cfg, 255); // with the white channels of the segment colour
        else
        {
            uint8_t hue = burst.hue, sat = 255;
            if (cfg.mode == 2) { hue = 28; sat = 210; }                                      // gold
            else if (cfg.mode == 3) hue = static_cast<uint8_t>(burst.hue + index * 256u / count); // rainbow burst
            const uint32_t rgb = FastLEDMath::hsv2rgb_rainbow(hue, sat, 255);
            color.r = (rgb >> 16) & 0xFF;
            color.g = (rgb >> 8) & 0xFF;
            color.b = rgb & 0xFF;
        }
        if (ageMs < WHITE_MS) // white-hot start (white channel when present) fades into the colour
        {
            const uint8_t toColor = static_cast<uint8_t>(ageMs * 255u / WHITE_MS);
            color = color.scaled(toColor);
            color.add(field.white(static_cast<uint8_t>(255u - toColor)));
        }
        return color.scaled(level);
    }

  public:
    const char* getName(const char* lang = nullptr) override
    {
        return EFFECT_NAME_DE_EN("Feuerwerk", "Fireworks");
    }

    const char* getDescription(const char* lang = nullptr) override
    {
        return EFFECT_DESC_DE_EN(
            "Raketen steigen auf und zerplatzen in Funken, die auseinanderfliegen, absinken und verglühen. Auf einer "
            "Matrix verteilen sich die Funken über die Nachbarspalten. Mit Weißkanal leuchten Blitz und weißglühende "
            "Funken in Weiß.",
            "Rockets rise and burst into sparks that fly apart, sink and burn out. On a matrix the sparks spread over "
            "the neighbouring columns. With a white channel the flash and the white-hot sparks use it.");
    }

    uint8_t getCapabilities() const override { return DIM_1D | DIM_2D; }
    uint8_t getParameterCount() const override { return 5; }

    const char* getParameterName(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return "Speed";
            case 1: return "Rockets";
            case 2: return "Sparks";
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
            case 1: return PARAM_LABEL_DE_EN("Raketen gleichzeitig", "Rockets at once");
            case 2: return PARAM_LABEL_DE_EN("Funken je Rakete", "Sparks per rocket");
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
            case 1: return PARAM_DESC_DE_EN("Raketen, die gleichzeitig unterwegs sind.", "Rockets in the air at the same time.");
            case 2: return PARAM_DESC_DE_EN("Funken je Explosion.", "Sparks per burst.");
            case 3: return PARAM_DESC_DE_EN("Bunt: jede Explosion eine Farbe; Primärfarbe: die Segmentfarbe samt Weißkanälen; Gold; Mehrfarbig: jeder Funke eine Farbe.",
                                            "Colourful: one colour per burst; primary colour: the segment colour with its white channels; gold; multicoloured: one colour per spark.");
            case 4: return PARAM_DESC_DE_EN("Raketen starten am anderen Ende.", "Rockets start at the other end.");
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
        if (index == 3) return 4;
        return 0;
    }

    const char* getEnumValueName(uint8_t index, uint8_t value) const override
    {
        if (index != 3) return nullptr;
        switch (value)
        {
            case 0: return "Bunt";
            case 1: return "Primärfarbe";
            case 2: return "Gold";
            case 3: return "Mehrfarbig";
            default: return nullptr;
        }
    }

    uint32_t getParameterMin(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 1;
            case 1: return 1;
            case 2: return 8;
            default: return 0;
        }
    }

    uint32_t getParameterMax(uint8_t index) const override
    {
        switch (index)
        {
            case 1: return 8;
            case 2: return 48;
            case 3: return 3;
            case 4: return 1;
            default: return 255;
        }
    }

    uint32_t getParameterDefault(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 128;
            case 1: return 4;
            case 2: return 32;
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

        const uint8_t rockets = cfg.option1 < 1 ? 1 : (cfg.option1 > 8 ? 8 : cfg.option1);
        const uint8_t sparks = cfg.option2 < 8 ? 8 : (cfg.option2 > 48 ? 48 : cfg.option2);
        const float height = static_cast<float>(field.height);
        const float radius = height * 0.2f < 3.0f ? 3.0f : height * 0.2f;
        // Horizontal spread follows the matrix shape: tall narrow columns keep the burst on a few columns
        float spreadX = 2.5f * static_cast<float>(field.width) / height;
        spreadX = spreadX < 0.05f ? 0.05f : (spreadX > 1.0f ? 1.0f : spreadX);
        const int32_t trail = 2 + static_cast<int32_t>(field.height / 50u);

        for (uint8_t k = 0; k < rockets; k++)
        {
            const uint32_t period = SLOT_MS + effectHash(k * 7u + 1u) % 1600u;
            const uint32_t local = timeMs + effectHash(k * 7u + 2u) % period;
            const uint32_t launch = local / period;
            const uint32_t age = local % period;

            Burst burst;
            burst.seed = effectHash((static_cast<uint32_t>(k) << 24) ^ (launch * 2654435761u));
            burst.riseMs = 750u + (burst.seed & 0x1FFu) % 450u;
            burst.lifeMs = 1400u + ((burst.seed >> 9) & 0x3FFu) % 600u; // rise + life < SLOT_MS
            burst.column = static_cast<int32_t>(effectHashUnit(burst.seed ^ 0x5bd1e995u) * field.width);
            burst.height = height * (0.55f + 0.33f * effectHashUnit(burst.seed + 11u));
            burst.hue = static_cast<uint8_t>(burst.seed >> 24);

            if (age < burst.riseMs)
            {
                // Rocket: decelerating rise with a flickering trail
                const float p = static_cast<float>(age) / static_cast<float>(burst.riseMs);
                const int32_t head = static_cast<int32_t>(burst.height * (1.0f - (1.0f - p) * (1.0f - p)));
                // Warm-white head: the white channel with an orange tint when the strip has one
                EffectPixel headColor;
                if (field.whites == 0) { headColor.r = 255; headColor.g = 210; headColor.b = 140; }
                else
                {
                    headColor = field.white(200);
                    headColor.r = 140;
                    headColor.g = 60;
                }
                field.plot(burst.column, head, headColor);
                for (int32_t i = 1; i <= trail; i++)
                {
                    uint8_t level = static_cast<uint8_t>(200 - i * 160 / trail);
                    if (effectHash(burst.seed + age / 40u + static_cast<uint32_t>(i)) & 1u) level >>= 1;
                    field.plot(burst.column, head - i, level, FastLEDMath::scale8(level, 150), FastLEDMath::scale8(level, 40));
                }
                continue;
            }

            const uint32_t sparkAge = age - burst.riseMs;
            if (sparkAge >= burst.lifeMs) continue; // dark until the next launch

            const float progress = static_cast<float>(sparkAge) / static_cast<float>(burst.lifeMs);
            const float remain = 1.0f - progress;
            const uint8_t level = static_cast<uint8_t>(255.0f * remain * (0.4f + 0.6f * remain));

            if (sparkAge < 80u) // flash at the burst point
            {
                const EffectPixel flash = field.white(255);
                for (int32_t i = -1; i <= 1; i++)
                    field.plot(burst.column, static_cast<int32_t>(burst.height) + i, flash);
            }

            for (uint8_t j = 0; j < sparks; j++)
            {
                float x, h;
                // Streak: the position 45 ms earlier, dimmer, under the spark
                if (sparkAge > 45u)
                {
                    spark(field, burst, j, sparks, static_cast<float>(sparkAge - 45u), radius, spreadX, x, h);
                    field.plot(nearest(x), nearest(h), sparkColor(field, cfg, burst, j, sparks, sparkAge, static_cast<uint8_t>(level / 3)));
                }
                // Glitter: the burning-out sparks flicker
                if (progress > 0.55f && (effectHash(burst.seed + j * 31u + sparkAge / 50u) & 3u) == 0) continue;
                spark(field, burst, j, sparks, static_cast<float>(sparkAge), radius, spreadX, x, h);
                field.plot(nearest(x), nearest(h), sparkColor(field, cfg, burst, j, sparks, sparkAge, level));
            }
        }
    }
};
