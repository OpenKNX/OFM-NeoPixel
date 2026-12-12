/**
 * @file FireEffect.h
 * @brief Fire2012 effect ported from FastLED - Realistic fire simulation (1D + 2D)
 *
 * Port of Mark Kriegsman's Fire2012 effect from FastLED.
 * Based on FastLED Fire2012.ino (MIT License) - https://github.com/FastLED/FastLED
 *
 * Consolidated effect: the former "Fire 2D" effect is now the 2D render path of
 * this effect (getCapabilities() advertises DIM_1D|DIM_2D, update2D()). On a
 * matrix each column simulates an independent fire column, heat rises from the
 * bottom row upward.
 *
 * @copyright Copyright (c) 2025 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "Effect.h"
#include "EffectGrid.h"
#include "FastLEDMath.h"

/**
 * Fire Effect - Port of FastLED Fire2012
 *
 * This basic one-dimensional 'fire' simulation works roughly as follows:
 * There's an underlying array of 'heat' cells, that model the temperature
 * at each point along the line. Every cycle through the simulation,
 * four steps are performed:
 *  1) All cells cool down a little bit, losing heat to the air
 *  2) The heat from each cell drifts 'up' and diffuses a little
 *  3) Sometimes randomly new 'sparks' of heat are added at the bottom
 *  4) The heat from each cell is rendered as a color into the LEDs
 * Steps 1-3 run at the pace of the speed parameter (takeSteps), step 4 every frame.
 */
class FireEffect : public Effect
{
  private:
    // Heat cells: one per LED up to MAX_HEAT_CELLS per strip or matrix column; longer ones share a cell between LEDs,
    // so the flames span the whole length (the flame height of the simulation is a few hundred cells)
    static const uint16_t MAX_HEAT_CELLS = 512;
    uint8_t _heat[MAX_HEAT_CELLS]; // 1D field
    uint16_t _numCells;            // 1D cells in use
    EffectBuffer _heat2D;          // 2D field on the heap, column-major
    EffectGrid _grid2D;            // 2D cells (width 0 = no 2D field)

    // Fire parameters
    uint8_t _cooling;       // How much heat dissipates (20-100, default 55)
    uint8_t _sparking;      // Chance of new sparks (50-200, default 120)
    bool _reverseDirection; // Whether fire goes up or down

    // Simulation pace: one step every 6400 / speed ms (speed 128 = 50 ms = one step per frame at the default 20 FPS)
    static const uint16_t STEP_MIN_MS = 10;
    static const uint16_t STEP_MAX_MS = 400;
    static const uint8_t MAX_STEPS_PER_FRAME = 4;
    uint16_t _stepAccuMs = 0;

    /** @brief Simulation steps due in this frame from speed and frame time; a backlog beyond MAX_STEPS_PER_FRAME is dropped */
    uint8_t takeSteps(uint8_t speed, uint32_t deltaTime)
    {
        uint32_t interval = speed ? 6400u / speed : STEP_MAX_MS;
        if (interval < STEP_MIN_MS) interval = STEP_MIN_MS;
        if (interval > STEP_MAX_MS) interval = STEP_MAX_MS;
        uint32_t accu = (uint32_t)_stepAccuMs + deltaTime;
        uint8_t steps = 0;
        while (accu >= interval && steps < MAX_STEPS_PER_FRAME)
        {
            accu -= interval;
            steps++;
        }
        if (accu >= interval) accu = 0;
        _stepAccuMs = (uint16_t)accu;
        return steps;
    }

  public:
    // Members are per-segment state: a second segment gets its own instance
    EFFECT_PER_SEGMENT_INSTANCE(FireEffect)

    FireEffect() : _numCells(0), _cooling(55), _sparking(120), _reverseDirection(false) { memset(_heat, 0, sizeof(_heat)); }

    uint8_t getCapabilities() const override { return DIM_1D | DIM_2D; }

    void update(Segment* segment, uint32_t deltaTime) override
    {
        if (!segment) return;

        auto& config = segment->getConfig();

        const uint8_t intensity = config.intensity;    // Master brightness scaling (0..255)
        const uint8_t option1 = config.option1;        // Cooling control (0=default)
        const uint8_t option2 = config.option2;        // Sparking probability (0=default)
        const bool reverseDir = config.feature1;       // ReverseDirection (parameter 3)
        const bool blueMode = config.feature2;         // Blue fire mode
        const uint16_t length = segment->getLength();
        if (length == 0) return;

        // Longer segments/bands share one heat cell between several pixels
        const uint16_t cells = (length > MAX_HEAT_CELLS) ? MAX_HEAT_CELLS : length;
        if (_numCells != cells)
        {
            _numCells = cells;
            memset(_heat, 0, sizeof(_heat)); // clear for the new size
        }
        uint8_t* const heat = _heat;

        // option1 -> cooling (0 = default)
        const uint8_t coolIn = (option1 == 0) ? 90 : option1;
        _cooling = 20 + (coolIn * 80) / 255;

        // option2 -> sparking (0 = default)
        const uint8_t sparkIn = (option2 == 0) ? 120 : option2;
        _sparking = 50 + (sparkIn * 150) / 255;

        // Reverse direction from parameter 3 (feature1)
        _reverseDirection = reverseDir;

        // Steps 1-3 as often as the speed asks for in this frame (0 = the heat field stays)
        const uint8_t steps = takeSteps(config.speed, deltaTime);
        for (uint8_t step = 0; step < steps; step++)
        {
            // Step 1. Cool down every cell a little
            for (uint16_t i = 0; i < _numCells; i++)
            {
                heat[i] = FastLEDMath::qsub8(heat[i],
                                              FastLEDMath::random8(0, ((_cooling * 10) / _numCells) + 2));
            }

            // Step 2. Heat from each cell drifts 'up' and diffuses a little
            for (int k = _numCells - 1; k >= 2; k--)
            {
                heat[k] = (heat[k - 1] + heat[k - 2] + heat[k - 2]) / 3;
            }

            // Step 3. Randomly ignite new 'sparks' of heat near the bottom
            if (FastLEDMath::random8() < _sparking)
            {
                int y = FastLEDMath::random8(7);
                if (y < _numCells)
                {
                    heat[y] = FastLEDMath::qadd8(heat[y],
                                                  FastLEDMath::random8(160, 255));
                }
            }
        }

        // Step 4. Map from heat cells to LED colors
        for (uint16_t j = 0; j < length; j++)
        {
            const uint16_t cell = (length == _numCells) ? j : (uint16_t)(((uint32_t)j * _numCells) / length);

            // Use feature2 for color mode (normal fire vs blue fire)
            uint32_t color;
            if (blueMode)
            {
                color = blueFire(heat[cell]); // Blue fire variant
            }
            else
            {
                color = heatColor(heat[cell]); // Normal fire
            }

            // Apply master brightness
            uint8_t r = ((color >> 16) & 0xFF);
            uint8_t g = ((color >> 8) & 0xFF);
            uint8_t b = (color & 0xFF);

            // Scale by master brightness
            r = FastLEDMath::scale8(r, intensity);
            g = FastLEDMath::scale8(g, intensity);
            b = FastLEDMath::scale8(b, intensity);

            // Set pixel (optionally reverse direction)
            uint16_t pixelnum;
            if (_reverseDirection)
            {
                pixelnum = (length - 1) - j;
            }
            else
            {
                pixelnum = j;
            }

            segment->setPixel(pixelnum, r, g, b);
        }
    }

    void reset() override
    {
        memset(_heat, 0, sizeof(_heat));
        if (_heat2D.size()) memset(_heat2D.data(), 0, _heat2D.size());
    }

    const char* getName(const char* lang = nullptr) override
    {
        return "Fire";
    }

    const char* getDescription(const char* lang = nullptr) override
    {
        return EFFECT_DESC_DE_EN(
                "Realistische Feuersimulation mit Flackern",
                "Realistic fire simulation with flickering");
    }

    // Parameter API
    uint8_t getParameterCount() const override { return 5; }

    const char* getParameterName(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return "Speed";
            case 1: return "Cooling";
            case 2: return "Sparking";
            case 3: return "ReverseDirection";
            case 4: return "BlueFireMode";
            default: return "";
        }
    }

    const char* getParameterLabel(uint8_t index, const char* lang = "de") const
    {
        switch (index)
        {
            case 0: return PARAM_LABEL_DE_EN("Geschwindigkeit", "Speed");
            case 1: return PARAM_LABEL_DE_EN("Abkühlung", "Cooling");
            case 2: return PARAM_LABEL_DE_EN("Funkenrate", "Sparking");
            case 3: return PARAM_LABEL_DE_EN("Richtung umkehren", "Reverse direction");
            case 4: return PARAM_LABEL_DE_EN("Blaues Feuer", "Blue fire");
            default: return "";
        }
    }

    const char* getParameterDescription(uint8_t index, const char* lang = "de") const override
    {
        switch (index)
        {
            case 0: return PARAM_DESC_DE_EN("Geschwindigkeit: Simulationsschritte (128 = ein Schritt alle 50 ms, 255 doppelt so schnell, 64 halb so schnell)", "Speed: simulation steps (128 = one step every 50 ms, 255 twice as fast, 64 half as fast)");
            case 1: return PARAM_DESC_DE_EN("Kühlrate: Wie schnell das Feuer abkühlt (20-100)", "Cooling rate: How fast the fire cools down (20-100)");
            case 2: return PARAM_DESC_DE_EN("Funkenrate: Wie oft neue Funken entstehen (50-200)", "Spark rate: How often new sparks appear (50-200)");
            case 3: return PARAM_DESC_DE_EN("Richtung umkehren: Feuer nach unten", "Reverse direction: Fire downwards");
            case 4: return PARAM_DESC_DE_EN("Blaufeuermodus: Blaues statt oranges Feuer", "Blue fire mode: Blue instead of orange fire");
            default: return "";
        }
    }

    ParameterType getParameterType(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return ParameterType::PARAM_UINT8;
            case 1: return ParameterType::PARAM_UINT8;
            case 2: return ParameterType::PARAM_UINT8;
            case 3: return ParameterType::PARAM_BOOL;
            case 4: return ParameterType::PARAM_BOOL;
            default: return ParameterType::PARAM_UINT8;
        }
    }

    uint32_t getParameterDefault(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 128; // Speed: one step every 50 ms
            case 1: return 90;  // Cooling (maps to ~55 in algorithm)
            case 2: return 120; // Sparking (maps to ~120 in algorithm)
            case 3: return 0;   // ReverseDirection off
            case 4: return 0;   // BlueFireMode off (normal orange fire)
            default: return 0;
        }
    }

    uint32_t getParameterMin(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 1; // Speed min
            case 1: return 0; // Cooling min (maps to 20)
            case 2: return 0; // Sparking min (maps to 50)
            case 3: return 0; // ReverseDirection false
            case 4: return 0; // BlueFireMode false
            default: return 0;
        }
    }

    uint32_t getParameterMax(uint8_t index) const override
    {
        switch (index)
        {
            case 0: return 255; // Speed max
            case 1: return 255; // Cooling max (maps to 100)
            case 2: return 255; // Sparking max (maps to 200)
            case 3: return 1;   // ReverseDirection true
            case 4: return 1;   // BlueFireMode true
            default: return 255;
        }
    }

    uint32_t getParameter(const Segment* segment, uint8_t index) const override
    {
        if (!segment) return 0;
        auto& config = segment->getConfig();
        switch (index)
        {
            case 0: return config.speed;    // Speed
            case 1: return config.option1;  // Cooling
            case 2: return config.option2;  // Sparking
            case 3: return config.feature1; // ReverseDirection
            case 4: return config.feature2; // BlueFireMode
            default: return 0;
        }
    }

    void setParameter(Segment* segment, uint8_t index, uint32_t value) override
    {
        if (!segment) return;
        auto& config = segment->getConfig();
        switch (index)
        {
            case 0: config.speed = static_cast<uint8_t>(value); break;   // Speed
            case 1: config.option1 = static_cast<uint8_t>(value); break; // Cooling (20-100)
            case 2: config.option2 = static_cast<uint8_t>(value); break; // Sparking (50-200)
            case 3: config.feature1 = static_cast<bool>(value); break;   // ReverseDirection
            case 4: config.feature2 = static_cast<bool>(value); break;   // BlueFireMode
            default: break;
        }
    }

    // ====================================================================
    // 2D rendering — per-column fire simulation
    // ====================================================================
    void update2D(Segment* segment, uint32_t deltaTime) override
    {
        if (!segment) return;
        const auto& geo = segment->getGeometry();
        if (geo.is1D()) { update(segment, deltaTime); return; }

        // One heat cell per LED, column-major, up to MAX_HEAT_CELLS rows (taller columns share cells between LEDs);
        // scale x scale cells per LED block only when the heap is short
        const uint16_t cellRows = geo.height > MAX_HEAT_CELLS ? MAX_HEAT_CELLS : geo.height;
        if (!_grid2D.fitsMatrix(geo.width, cellRows))
        {
            _grid2D.fit(_heat2D, geo.width, cellRows, 1, 0, 0, 1);
            _stepAccuMs = 0;
        }
        if (!_grid2D.valid())
        {
            segment->clear();
            return;
        }
        const uint16_t w = _grid2D.width;
        const uint16_t h = _grid2D.height;
        uint8_t* const heat = _heat2D.data();

        auto& cfg = segment->getConfig();
        uint8_t coolingIn = cfg.option1 ? cfg.option1 : 90;
        uint8_t sparkingIn = cfg.option2 ? cfg.option2 : 120;
        bool blue = cfg.feature2;
        bool reverse = cfg.feature1; // ReverseDirection (parameter 3)
        uint8_t intensity = cfg.intensity;

        const uint8_t steps = takeSteps(cfg.speed, deltaTime);
        for (uint8_t step = 0; step < steps; step++)
            for (uint16_t x = 0; x < w; x++) simulateColumn2D(heat + static_cast<size_t>(x) * h, h, coolingIn, sparkingIn);

        for (uint16_t x = 0; x < w; x++)
        {
            const uint8_t* column = heat + static_cast<size_t>(x) * h;
            for (uint16_t y = 0; y < h; y++)
            {
                const uint16_t row = reverse ? y : (h - 1 - y);
                uint32_t color = blue ? blueFire(column[row]) : heatColor(column[row]);
                uint8_t r = FastLEDMath::scale8((color >> 16) & 0xFF, intensity);
                uint8_t g = FastLEDMath::scale8((color >> 8) & 0xFF, intensity);
                uint8_t b = FastLEDMath::scale8(color & 0xFF, intensity);
                fillCell2D(segment, x, y, geo.height, r, g, b);
            }
        }
    }

  private:
    /** @brief Paint one 2D cell: its LED block, the cell rows stretched over the matrix height */
    void fillCell2D(Segment* segment, uint16_t cx, uint16_t cy, uint16_t matrixHeight, uint8_t r, uint8_t g, uint8_t b) const
    {
        const uint32_t s = _grid2D.scale, rows = _grid2D.matrixHeight; // rows = cell rows before scaling
        const uint32_t v0 = cy * s, v1 = (v0 + s < rows) ? v0 + s : rows;
        const uint32_t y0 = v0 * matrixHeight / rows, y1 = v1 * matrixHeight / rows;
        const uint32_t x0 = cx * s, x1 = (x0 + s < _grid2D.matrixWidth) ? x0 + s : _grid2D.matrixWidth;
        for (uint32_t y = y0; y < y1; y++)
            for (uint32_t x = x0; x < x1; x++)
                segment->setPixelXY(static_cast<uint16_t>(x), static_cast<uint16_t>(y), r, g, b);
    }

    /** @brief One Fire2012 step of a heat column; cell 0 is the base */
    void simulateColumn2D(uint8_t* column, uint16_t h, uint8_t cooling, uint8_t sparking)
    {
        if (h == 0) return;
        // Step 1: cool down
        const uint32_t coolMax = (cooling * 10u) / h + 2u;
        const uint8_t cool = static_cast<uint8_t>(coolMax > 255u ? 255u : coolMax);
        for (uint16_t y = 0; y < h; y++)
            column[y] = FastLEDMath::qsub8(column[y], FastLEDMath::random8(0, cool));
        // Step 2: heat drifts up
        for (int y = h - 1; y >= 2; y--)
            column[y] = (column[y - 1] + column[y - 2] + column[y - 2]) / 3;
        // Step 3: random sparks at the bottom
        if (FastLEDMath::random8() < sparking)
        {
            const uint8_t y = FastLEDMath::random8() % (h < 3 ? h : 3);
            column[y] = FastLEDMath::qadd8(column[y], FastLEDMath::random8(160, 255));
        }
    }

    /**
     * Convert heat value to fire color (black->red->yellow->white)
     * Based on FastLED's HeatColor function
     */
    uint32_t heatColor(uint8_t temperature)
    {
        uint8_t heatramp = temperature & 0x3F; // 0..63
        heatramp <<= 2;                        // scale up to 0..252

        // figure out which third of the spectrum we're in:
        if (temperature & 0x80)
        {
            // hottest third - yellow to white
            uint8_t r = 255;
            uint8_t g = 255;
            uint8_t b = heatramp;
            return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
        else if (temperature & 0x40)
        {
            // middle third - red to yellow
            uint8_t r = 255;
            uint8_t g = heatramp;
            uint8_t b = 0;
            return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
        else
        {
            // coolest third - black to red
            uint8_t r = heatramp;
            uint8_t g = 0;
            uint8_t b = 0;
            return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
    }

    /**
     * Convert heat value to blue fire color (black->blue->cyan->white)
     */
    uint32_t blueFire(uint8_t temperature)
    {
        uint8_t heatramp = temperature & 0x3F; // 0..63
        heatramp <<= 2;                        // scale up to 0..252

        // figure out which third of the spectrum we're in:
        if (temperature & 0x80)
        {
            // hottest third - cyan to white
            uint8_t r = heatramp;
            uint8_t g = 255;
            uint8_t b = 255;
            return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
        else if (temperature & 0x40)
        {
            // middle third - blue to cyan
            uint8_t r = 0;
            uint8_t g = heatramp;
            uint8_t b = 255;
            return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
        else
        {
            // coolest third - black to blue
            uint8_t r = 0;
            uint8_t g = 0;
            uint8_t b = heatramp;
            return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
    }
};