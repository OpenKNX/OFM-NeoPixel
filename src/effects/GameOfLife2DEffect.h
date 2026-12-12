/**
 * @file GameOfLife2DEffect.h
 * @brief Conway's Game of Life on a 2D LED matrix
 *
 * Cellular automaton (rules B3/S23) on a toroidal (wrap-around) grid.
 * The board is seeded randomly and re-seeds automatically when the
 * population dies out or the pattern stagnates (still life / period-2
 * oscillator), so the matrix never gets stuck on a dead image.
 *
 * Parameters:
 *   0 Speed        — generation speed 1-255 (default: 64)
 *   1 Hue          — base colour hue 0-255 (default: 96 = green)
 *   2 ColorMode    — 0=uniform, 1=age heat, 2=position rainbow (default: 1)
 *   3 SpawnDensity — initial fill density in percent 5-95 (default: 30)
 *
 * @copyright Copyright (c) 2025 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "Effect.h"
#include "EffectGrid.h"
#include "FastLEDMath.h"
#include <string.h>

class GameOfLife2DEffect : public Effect
{
  private:
    uint32_t _lastUpdate = 0; ///< delta-time accumulator (ms)

    // Cells on the heap, one per LED (scale x scale LEDs per cell when the heap is short):
    // age per cell (0 = dead, else consecutive generations alive), then three row copies for the in-place step.
    EffectBuffer _mem;
    EffectGrid _grid;
    bool _seeded = false;

    // Stagnation detection: re-seed when the board no longer changes.
    uint32_t _hashPrev1 = 0;
    uint32_t _hashPrev2 = 0;
    uint16_t _stagnantGens = 0;
    uint8_t  _hueShift = 0; ///< slow hue rotation for the colour modes

    static constexpr uint16_t STAGNATION_LIMIT = 30; ///< gens before forced re-seed

    // Supports inverted output ranges (outMax < outMin) — plain unsigned math
    // underflows there and produces garbage step times.
    static uint32_t mapLinear(uint32_t value, uint32_t inMin, uint32_t inMax, uint32_t outMin, uint32_t outMax)
    {
        if (inMax <= inMin) return outMin;
        if (value <= inMin) return outMin;
        if (value >= inMax) return outMax;
        const uint32_t span = inMax - inMin;
        if (outMax >= outMin)
            return outMin + ((value - inMin) * (outMax - outMin)) / span;
        return outMin - ((value - inMin) * (outMin - outMax)) / span;
    }

    uint8_t* age() { return _mem.data(); }
    const uint8_t* age() const { return _mem.data(); }
    uint8_t* row(uint16_t y) { return age() + static_cast<size_t>(y) * _grid.width; }
    uint8_t* rowCopy(uint8_t n) { return age() + _grid.cells() + static_cast<size_t>(n) * _grid.width; }

    void seed(const EffectConfig& cfg)
    {
        uint8_t density = cfg.option3;
        if (density < 5) density = 5;
        if (density > 95) density = 95;

        const size_t cells = _grid.cells();
        for (size_t i = 0; i < cells; i++)
            age()[i] = (FastLEDMath::random16(100) < density) ? 1 : 0;

        _stagnantGens = 0;
        _hashPrev1 = 0;
        _hashPrev2 = 0;
        _seeded = true;
    }

    void resetState(Segment* segment)
    {
        const auto& geo = segment->getGeometry();
        _lastUpdate = 0;
        _seeded = false;
        // cells + three row copies (row 0, the previous row and the current row before the step)
        if (_grid.fit(_mem, geo.width, geo.height, 1, 3)) seed(segment->getConfig());
    }

    uint32_t hashGrid() const
    {
        // FNV-1a over the live/dead state.
        uint32_t h = 2166136261u;
        const size_t cells = _grid.cells();
        for (size_t i = 0; i < cells; i++)
        {
            h ^= (age()[i] != 0);
            h *= 16777619u;
        }
        return h;
    }

    /** @brief Live neighbours of column x in three rows, wrap-around edges */
    uint8_t countNeighbours(const uint8_t* above, const uint8_t* same, const uint8_t* below, uint16_t x) const
    {
        const uint16_t w = _grid.width;
        const uint16_t xl = (x == 0) ? w - 1 : x - 1;
        const uint16_t xr = (x + 1 == w) ? 0 : x + 1;
        return (above[xl] != 0) + (above[x] != 0) + (above[xr] != 0) + (same[xl] != 0) + (same[xr] != 0) +
               (below[xl] != 0) + (below[x] != 0) + (below[xr] != 0);
    }

    void stepGeneration(Segment* segment)
    {
        const uint16_t w = _grid.width;
        const uint16_t h = _grid.height;
        uint8_t* row0 = rowCopy(0); // row 0 before the step: below the last row
        uint8_t* prev = rowCopy(1); // row y-1 before the step
        uint8_t* cur = rowCopy(2);  // row y before the step
        memcpy(row0, row(0), w);
        uint32_t population = 0;

        for (uint16_t y = 0; y < h; y++)
        {
            memcpy(cur, row(y), w);
            const uint8_t* above = (y == 0) ? row(h - 1) : prev; // row h-1 is stepped last: still old
            const uint8_t* below = (y + 1 == h) ? row0 : row(y + 1);
            uint8_t* out = row(y);
            for (uint16_t x = 0; x < w; x++)
            {
                const uint8_t n = countNeighbours(above, cur, below, x);
                const bool wasAlive = cur[x] != 0;
                // Conway B3/S23: born on 3, survives on 2 or 3.
                const bool aliveNow = wasAlive ? (n == 2 || n == 3) : (n == 3);
                out[x] = aliveNow ? static_cast<uint8_t>(cur[x] < 255 ? cur[x] + 1 : 255) : 0;
                if (aliveNow) population++;
            }
            uint8_t* t = prev;
            prev = cur;
            cur = t;
        }

        _hueShift += 2;

        // Stagnation: extinct, a still life (hash repeats), or a period-2
        // oscillator (hash matches two generations back).
        const uint32_t hash = hashGrid();
        if (population == 0 || hash == _hashPrev1 || hash == _hashPrev2)
            _stagnantGens++;
        else
            _stagnantGens = 0;
        _hashPrev2 = _hashPrev1;
        _hashPrev1 = hash;

        if (population == 0 || _stagnantGens > STAGNATION_LIMIT)
            seed(segment->getConfig());
    }

    void draw(Segment* segment)
    {
        const auto& cfg = segment->getConfig();
        const uint8_t baseHue = cfg.option1;
        const uint8_t colorMode = cfg.option2;
        const uint16_t w = _grid.width;
        const uint16_t h = _grid.height;

        for (uint16_t y = 0; y < h; y++)
        {
            for (uint16_t x = 0; x < w; x++)
            {
                const uint8_t a = age()[static_cast<size_t>(y) * w + x];
                if (!a)
                {
                    _grid.fillCell(segment, x, y, 0, 0, 0);
                    continue;
                }

                uint8_t hue;
                switch (colorMode)
                {
                    case 1: // age heat: hue warms/shifts the longer a cell survives
                        hue = static_cast<uint8_t>(baseHue + (a > 40 ? 40 : a) * 3);
                        break;
                    case 2: // position rainbow with slow rotation
                        hue = static_cast<uint8_t>(baseHue + _hueShift + (x * 256u / w + y * 256u / h) / 2);
                        break;
                    default: // uniform
                        hue = baseHue;
                        break;
                }

                // Fresh cells flash slightly white, then settle to full saturation.
                const uint8_t sat = (a <= 1) ? 150 : 255;
                const uint32_t rgb = FastLEDMath::hsv2rgb_rainbow(hue, sat, 255);
                _grid.fillCell(segment, x, y, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
            }
        }
    }

  public:
    // Members are per-segment state: a second segment gets its own instance
    EFFECT_PER_SEGMENT_INSTANCE(GameOfLife2DEffect)

    const char* getName(const char* lang = nullptr) override
    {
        return EFFECT_NAME_DE_EN("Game of Life 2D", "Game of Life 2D");
    }

    const char* getDescription(const char* lang = nullptr) override
    {
        return EFFECT_DESC_DE_EN(
            "Conways \"Spiel des Lebens\" auf einer 2D LED-Matrix. Zellulärer Automat mit "
            "umlaufenden Rändern; startet zufällig neu, wenn die Population ausstirbt oder erstarrt.",
            "Conway's Game of Life on a 2D LED matrix. Cellular automaton with wrap-around edges; "
            "re-seeds automatically when the population dies out or stagnates.");
    }

    uint8_t getCapabilities() const override { return DIM_2D; }

    uint8_t getParameterCount() const override { return 4; }

    const char* getParameterName(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return "Speed";
            case 1: return "Hue";
            case 2: return "ColorMode";
            case 3: return "SpawnDensity";
            default: return nullptr;
        }
    }

    const char* getParameterLabel(uint8_t index, const char* lang = "de") const
    {
        switch (index)
        {
            case 0: return PARAM_LABEL_DE_EN("Geschwindigkeit", "Speed");
            case 1: return PARAM_LABEL_DE_EN("Farbton", "Hue");
            case 2: return PARAM_LABEL_DE_EN("Farbmodus", "Colour mode");
            case 3: return PARAM_LABEL_DE_EN("Startdichte (%)", "Start density (%)");
            default: return "";
        }
    }

    const char* getParameterDescription(uint8_t index, const char* lang = "de") const override
    {
        switch (index)
        {
            case 0: return PARAM_DESC_DE_EN("Geschwindigkeit der Generationen.", "Generation speed.");
            case 1: return PARAM_DESC_DE_EN("Basis-Farbton der lebenden Zellen.", "Base hue of living cells.");
            case 2: return PARAM_DESC_DE_EN("Farbmodus: 0=einfarbig, 1=Alters-Heat, 2=Positions-Rainbow.",
                                            "Colour mode: 0=uniform, 1=age heat, 2=position rainbow.");
            case 3: return PARAM_DESC_DE_EN("Anfangsdichte der zufälligen Startbelegung (Prozent).",
                                            "Initial random fill density (percent).");
            default: return nullptr;
        }
    }

    ParameterType getParameterType(uint8_t index) const override
    {
        if (index == 2) return ParameterType::PARAM_ENUM; // ColorMode
        return ParameterType::PARAM_UINT8;
    }

    const char* getEnumValueName(uint8_t paramIndex, uint8_t enumValue) const override
    {
        if (paramIndex != 2) return nullptr;
        switch (enumValue)
        {
            case 0: return "Einfarbig";
            case 1: return "Alters-Heat";
            case 2: return "Positions-Regenbogen";
            default: return nullptr;
        }
    }

    uint8_t getEnumValueCount(uint8_t paramIndex) const override
    {
        return (paramIndex == 2) ? 3 : 0;
    }

    uint32_t getParameterMin(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 1;  // Speed
            case 1: return 0;  // Hue
            case 2: return 0;  // ColorMode
            case 3: return 5;  // SpawnDensity
        }
        return 0;
    }

    uint32_t getParameterMax(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 255; // Speed
            case 1: return 255; // Hue
            case 2: return 2;   // ColorMode
            case 3: return 95;  // SpawnDensity
        }
        return 255;
    }

    uint32_t getParameterDefault(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 64;  // Speed
            case 1: return 96;  // Hue (green)
            case 2: return 1;   // ColorMode (age heat)
            case 3: return 30;  // SpawnDensity 30%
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
            case 3: return cfg.option3;
        }
        return 0;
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
            case 3: cfg.option3 = static_cast<uint8_t>(value); break;
            default: break;
        }
    }

    void update(Segment* segment, uint32_t deltaTime) override
    {
        (void)segment;
        (void)deltaTime;
    }

    void update2D(Segment* segment, uint32_t deltaTime) override
    {
        if (!segment) return;
        const auto& geo = segment->getGeometry();
        if (geo.is1D() || geo.width < 2 || geo.height < 2) return;

        if (!_grid.fitsMatrix(geo.width, geo.height))
        {
            resetState(segment);
            if (_seeded) draw(segment);
            else segment->clear();
            return;
        }
        if (!_seeded)
        {
            // Not even the coarsest grid fits the heap: dark instead of the previous effect's last frame
            if (!_grid.valid())
            {
                segment->clear();
                return;
            }
            seed(segment->getConfig());
        }

        _lastUpdate += deltaTime;
        const auto& cfg = segment->getConfig();
        uint16_t stepMs = static_cast<uint16_t>(mapLinear(cfg.speed, 1, 255, 800, 60));
        if (stepMs == 0) stepMs = 1;

        // At most 4 generations per frame: a large board after a long frame does not stall the loop
        for (uint8_t steps = 0; _lastUpdate >= stepMs && steps < 4; steps++)
        {
            _lastUpdate -= stepMs;
            stepGeneration(segment);
        }
        if (_lastUpdate >= stepMs) _lastUpdate = 0; // drop the backlog

        draw(segment);
    }
};
