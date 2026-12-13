/**
 * @file StarrySkyEffect.h
 * @brief Fixed stars that scintillate softly, with shooting stars now and then, over the matrix (2D) or along the strip (1D)
 *
 * Every LED is a star or sky by a fixed hash; a star has its own brightness (many faint, few bright), colour
 * temperature and twinkle rate. Shooting stars fall down a column with a fading trail (diagonally on a wide
 * matrix). Everything follows from the effect time and fixed hashes.
 *
 * Parameters:
 *   0 Speed         — time scale 1-255 (default: 128 = real time)
 *   1 Density       — stars per 100 LEDs 1-30 (default: 6)
 *   2 ShootingStars — shooting stars per minute 0-20 (default: 3)
 *   3 ColorMode     — 0=Natürlich, 1=Primärfarbe, 2=Bunt (default: 0)
 *   4 Background    — night-blue background 0-255 (default: 0)
 *
 * @copyright Copyright (c) 2026 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "Effect.h"
#include "EffectSimTime.h"
#include "FastLEDMath.h"

class StarrySkyEffect : public Effect
{
  public:
    const char* getName(const char* lang = nullptr) override
    {
        return EFFECT_NAME_DE_EN("Sternenhimmel", "Starry Sky");
    }

    const char* getDescription(const char* lang = nullptr) override
    {
        return EFFECT_DESC_DE_EN(
            "Feste Sterne funkeln leise, jeder mit eigener Helligkeit und Farbe, ab und zu zieht eine Sternschnuppe "
            "mit Schweif vorbei. Mit Weißkanal leuchten die Sterne in Weiß, auf RGBCCT warm und kalt gemischt.",
            "Fixed stars twinkle softly, each with its own brightness and colour, and now and then a shooting star "
            "passes with a trail. With a white channel the stars use it, on RGBCCT mixed warm and cool.");
    }

    uint8_t getCapabilities() const override { return DIM_1D | DIM_2D; }
    uint8_t getParameterCount() const override { return 5; }

    const char* getParameterName(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return "Speed";
            case 1: return "Density";
            case 2: return "ShootingStars";
            case 3: return "ColorMode";
            case 4: return "Background";
            default: return nullptr;
        }
    }

    const char* getParameterLabel(uint8_t index, const char* lang = "de") const
    {
        switch (index)
        {
            case 0: return PARAM_LABEL_DE_EN("Geschwindigkeit", "Speed");
            case 1: return PARAM_LABEL_DE_EN("Sterndichte", "Star density");
            case 2: return PARAM_LABEL_DE_EN("Sternschnuppen pro Minute", "Shooting stars per minute");
            case 3: return PARAM_LABEL_DE_EN("Farbmodus", "Colour mode");
            case 4: return PARAM_LABEL_DE_EN("Nachthimmel", "Night sky");
            default: return "";
        }
    }

    const char* getParameterDescription(uint8_t index, const char* lang = "de") const override
    {
        switch (index)
        {
            case 0: return PARAM_DESC_DE_EN("Zeitmaßstab (128 = Echtzeit).", "Time scale (128 = real time).");
            case 1: return PARAM_DESC_DE_EN("Sterne je 100 LEDs.", "Stars per 100 LEDs.");
            case 2: return PARAM_DESC_DE_EN("Mittlere Zahl der Sternschnuppen pro Minute (0 = keine).", "Average shooting stars per minute (0 = none).");
            case 3: return PARAM_DESC_DE_EN("Natürlich: weiße, bläuliche und warme Sterne; Primärfarbe: die Segmentfarbe samt Weißkanälen; Bunt: jeder Stern eine Farbe.",
                                            "Natural: white, bluish and warm stars; primary colour: the segment colour with its white channels; colourful: one colour per star.");
            case 4: return PARAM_DESC_DE_EN("Helligkeit eines nachtblauen Hintergrunds (0 = dunkel).", "Level of a night-blue background (0 = dark).");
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
            case 3: return 3;
            default: return 0;
        }
    }

    const char* getEnumValueName(uint8_t index, uint8_t value) const override
    {
        if (index != 3) return nullptr;
        switch (value)
        {
            case 0: return "Natürlich";
            case 1: return "Primärfarbe";
            case 2: return "Bunt";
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
            case 1: return 30;
            case 2: return 20;
            case 3: return 2;
            default: return 255;
        }
    }

    uint32_t getParameterDefault(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 128;
            case 1: return 6;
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
            case 4: return cfg.option3;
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
            case 4: cfg.option3 = static_cast<uint8_t>(value); break;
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
    static constexpr uint8_t METEOR_SLOTS = 2;

    struct Sky
    {
        const EffectColumns* field;
        const EffectConfig* cfg;
        uint32_t t;
        uint32_t threshold; ///< star when hash % 1000 is below
        EffectPixel night;
    };

    /** @brief Star or sky at one LED, from the effect time alone */
    static EffectPixel at(const Sky& s, int32_t x, int32_t h)
    {
        EffectPixel p = s.night;
        const uint32_t hv = effectHash(static_cast<uint32_t>(x) * 0x9E3779B1u ^ static_cast<uint32_t>(h) * 0x85EBCA77u ^ 0x51ED27u);
        if (hv % 1000u >= s.threshold) return p;

        // Brightness 40..255, most stars faint
        const uint32_t u = (hv >> 10) & 0xFFu;
        const uint32_t base = 40u + u * u * 215u / 65025u;
        // Twinkle: period 1.5..6.5 s, every eighth star twinkles deeply
        const uint32_t period = 1500u + (hv >> 18) % 5000u;
        const uint8_t wave = FastLEDMath::sin8(static_cast<uint8_t>((s.t % period) * 256u / period + (hv >> 24)));
        const uint32_t level = (hv & 7u) == 0u ? base * (60u + wave * 195u / 255u) / 255u : base * (166u + wave * 89u / 255u) / 255u;
        const uint8_t l = static_cast<uint8_t>(level);

        EffectPixel star;
        if (s.cfg->mode == 1) star = s.field->primary(*s.cfg, l);
        else if (s.cfg->mode == 2)
        {
            const uint32_t c = FastLEDMath::hsv2rgb_rainbow(static_cast<uint8_t>(hv >> 16), 170, l);
            star.r = (c >> 16) & 0xFF;
            star.g = (c >> 8) & 0xFF;
            star.b = c & 0xFF;
        }
        else
        {
            const uint32_t kind = (hv >> 4) % 20u; // 13 white, 4 bluish, 3 warm
            if (kind < 13u) star = s.field->white(l);
            else if (kind < 17u)
            {
                star = s.field->coolWhite(l);
                star.b = FastLEDMath::qadd8(star.b, static_cast<uint8_t>(l / 4u));
            }
            else
            {
                star = s.field->warmWhite(l);
                star.r = FastLEDMath::qadd8(star.r, static_cast<uint8_t>(l / 5u));
            }
        }
        p.add(star);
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

        Sky sky;
        sky.field = &field;
        sky.cfg = &cfg;
        sky.t = t;
        const uint32_t density = cfg.option1 < 1 ? 1u : (cfg.option1 > 30 ? 30u : cfg.option1);
        sky.threshold = density * 10u;
        sky.night.r = static_cast<uint8_t>(cfg.option3 / 20u);
        sky.night.g = static_cast<uint8_t>(cfg.option3 / 14u);
        sky.night.b = static_cast<uint8_t>(cfg.option3 / 4u);

        for (int32_t x = field.xFrom; x < field.xTo; x++)
            for (int32_t h = 0; h < field.height; h++) field.plot(x, h, at(sky, x, h));

        const uint32_t perMinute = cfg.option2 > 20 ? 20u : cfg.option2;
        if (perMinute == 0) return;
        const uint32_t height = field.height;
        // A wide matrix lets the shooting star cross columns: half a column per LED of descent
        const bool diagonal = field.width > 1 && static_cast<uint32_t>(field.width) * 3u >= height;
        const int32_t trail = height / 12u < 3u ? 3 : static_cast<int32_t>(height / 12u);

        for (uint8_t k = 0; k < METEOR_SLOTS; k++)
        {
            const uint32_t period = 60000u * METEOR_SLOTS / perMinute;
            const uint32_t local = t + effectHash(k * 31u + 9u) % period;
            const uint32_t age = local % period;
            const uint32_t seed = effectHash((static_cast<uint32_t>(k) << 26) ^ ((local / period) * 2654435761u));
            const uint32_t duration = 600u + seed % 700u;
            const uint32_t start = (seed >> 10) % (period - duration);
            if (age < start || age >= start + duration) continue;

            const uint32_t p = (age - start) * 256u / duration; // 0..255
            const int32_t startH = static_cast<int32_t>(height * (192u + ((seed >> 20) & 63u)) / 256u);
            const int32_t length = static_cast<int32_t>(height * (64u + ((seed >> 4) & 63u)) / 256u);
            const int32_t column = static_cast<int32_t>(effectHash(seed + 77u) % field.width);
            const int32_t dir = (seed & 1u) ? 1 : -1;
            const int32_t descent256 = length * static_cast<int32_t>(p); // LEDs * 256
            const uint8_t env = FastLEDMath::sin8(static_cast<uint8_t>(p / 2u)); // brightens, then fades

            for (int32_t i = 0; i <= trail; i++)
            {
                const int32_t down256 = descent256 - i * 256;
                if (down256 < 0) break;
                const int32_t h = startH - (down256 >> 8);
                const int32_t x = diagonal ? column + dir * (down256 >> 9) : column;
                if (x < field.xFrom || x >= field.xTo || h < 0 || h >= field.height) continue;
                const uint32_t fade = static_cast<uint32_t>(trail - i) * 255u / static_cast<uint32_t>(trail);
                const uint8_t level = static_cast<uint8_t>(fade * fade / 255u * env / 255u);
                if (level == 0) continue;
                EffectPixel px = at(sky, x, h);
                px.add(field.coolWhite(level));
                if (i == 0) px.add(field.white(static_cast<uint8_t>(env / 2u)));
                field.plot(x, h, px);
            }
        }
    }
};
