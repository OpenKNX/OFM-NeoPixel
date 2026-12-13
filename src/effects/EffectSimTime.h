/**
 * @file EffectSimTime.h
 * @brief Hash and column plotting for effects computed from the effect time alone (Segment::getEffectTime())
 *
 * An effect that derives every pixel from its effect time and fixed hashes (no free-running random state)
 * renders the same picture on every device that has the same time; the Effektkette master sends its effect time,
 * so one global matrix can span the chain.
 *
 * @copyright Copyright (c) 2026 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "FastLEDMath.h"
#include <stdint.h>

/** @brief 32-bit integer hash (lowbias32) */
inline uint32_t effectHash(uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    return value ^ (value >> 16);
}

/** @brief Hash mapped to 0..1 */
inline float effectHashUnit(uint32_t value)
{
    return static_cast<float>(effectHash(value) >> 8) * (1.0f / 16777216.0f);
}

/** @brief One LED value with the white channels (ww = W on RGBW) */
struct EffectPixel
{
    uint8_t r = 0, g = 0, b = 0, ww = 0, cw = 0;

    /** @brief This value dimmed by level (255 = unchanged) */
    EffectPixel scaled(uint8_t level) const
    {
        if (level == 255) return *this; // scale8(x, 255) would drop one step
        EffectPixel p;
        p.r = FastLEDMath::scale8(r, level);
        p.g = FastLEDMath::scale8(g, level);
        p.b = FastLEDMath::scale8(b, level);
        p.ww = FastLEDMath::scale8(ww, level);
        p.cw = FastLEDMath::scale8(cw, level);
        return p;
    }

    /** @brief Saturating sum of two LED values */
    void add(const EffectPixel& o)
    {
        r = FastLEDMath::qadd8(r, o.r);
        g = FastLEDMath::qadd8(g, o.g);
        b = FastLEDMath::qadd8(b, o.b);
        ww = FastLEDMath::qadd8(ww, o.ww);
        cw = FastLEDMath::qadd8(cw, o.cw);
    }
};

/**
 * @brief Column field of an effect: the global matrix in 2D (spans an Effektkette), one column along the strip in 1D
 *
 * Heights count from the floor: row height-1 in 2D and index 0 in 1D; reverse swaps the ends.
 */
struct EffectColumns
{
    Segment* segment = nullptr;
    uint16_t width = 0;  ///< columns (1 in 1D)
    uint16_t height = 0; ///< LEDs per column
    uint16_t xFrom = 0;  ///< first column this device shows (Effektkette: its own panel)
    uint16_t xTo = 0;    ///< one past the last column this device shows
    uint8_t whites = 0;  ///< white channels written: 0 = RGB, 1 = W, 2 = WW + CW (0 when a strip under the segment has none)
    bool is1D = true;
    bool reverse = false;

    /** @return false when the segment has no usable field */
    bool begin(Segment* seg, bool reverseDirection)
    {
        segment = seg;
        reverse = reverseDirection;
        is1D = !seg->is2D(); // a 3D segment runs update(): one column along all LEDs
        const VirtualStrip* strip = seg->getVirtualStrip();
        const uint8_t bytes = strip ? strip->getBytesPerLed() : 3;
        whites = bytes >= 5 ? 2 : (bytes == 4 ? 1 : 0);
        // A device with RGB and RGBW strips has a white buffer, but an RGB strip drops W: mix white from RGB there
        if (whites != 0 && !strip->rangeOutputsWhite(seg->getStartLed(), seg->getEndLed())) whites = 0;
        width = is1D ? 1 : seg->getRenderWidth();
        height = is1D ? seg->getLength() : seg->getRenderHeight();
        xFrom = 0;
        xTo = width;
        // Effektkette: the panel window of mapGlobalXYToLocal(), so columns of other devices are not computed
        const uint16_t total = seg->getVirtualTotalLength();
        const uint16_t offset = seg->getVirtualOffset();
        if (!is1D && total > 0 && height > 0 && total % height == 0 && offset % height == 0)
        {
            const uint32_t from = offset / height;
            const uint32_t to = from + seg->getGeometry().width;
            xFrom = static_cast<uint16_t>(from < width ? from : width);
            xTo = static_cast<uint16_t>(to < width ? to : width);
        }
        return width != 0 && height >= 2;
    }

    /** @brief White of the given level: the white channel when the strip has one, else R = G = B */
    EffectPixel white(uint8_t level) const
    {
        EffectPixel p;
        if (whites == 0) p.r = p.g = p.b = level;
        else if (whites == 1) p.ww = level;
        else
        {
            p.ww = static_cast<uint8_t>(level - level / 2); // neutral white from both channels
            p.cw = static_cast<uint8_t>(level / 2);
        }
        return p;
    }

    /** @brief Warm white: WW on RGBCCT, W with a red tint on RGBW, mixed from RGB without a white channel */
    EffectPixel warmWhite(uint8_t level) const
    {
        EffectPixel p;
        if (whites == 0)
        {
            p.r = level;
            p.g = FastLEDMath::scale8(level, 170);
            p.b = FastLEDMath::scale8(level, 80);
        }
        else
        {
            p.ww = level;
            if (whites == 1) p.r = static_cast<uint8_t>(level / 8u);
        }
        return p;
    }

    /** @brief Cool white: CW on RGBCCT, W with a blue tint on RGBW, mixed from RGB without a white channel */
    EffectPixel coolWhite(uint8_t level) const
    {
        EffectPixel p;
        if (whites == 0)
        {
            p.r = FastLEDMath::scale8(level, 190);
            p.g = FastLEDMath::scale8(level, 215);
            p.b = level;
        }
        else if (whites == 1)
        {
            p.ww = level;
            p.b = static_cast<uint8_t>(level / 6u);
        }
        else
            p.cw = level;
        return p;
    }

    /** @brief Segment primary colour with its white channels, scaled by level */
    EffectPixel primary(const EffectConfig& cfg, uint8_t level) const
    {
        EffectPixel p;
        p.r = cfg.r();
        p.g = cfg.g();
        p.b = cfg.b();
        if (whites >= 1) p.ww = cfg.w();
        if (whites == 2) p.cw = cfg.cw();
        return p.scaled(level);
    }

    /** @brief Set one LED with white channels; on RGBW the two white values add up in W, on RGB they are dropped */
    void plot(int32_t x, int32_t h, const EffectPixel& p) const
    {
        if (x < 0 || x >= width || h < 0 || h >= height) return;
        const uint16_t along = static_cast<uint16_t>(reverse ? height - 1 - h : h);
        const uint16_t gx = static_cast<uint16_t>(x);
        const uint16_t gy = static_cast<uint16_t>(height - 1 - along);
        if (whites == 0)
        {
            if (is1D) segment->setPixel(along, p.r, p.g, p.b);
            else segment->setPixelGlobalXY(gx, gy, p.r, p.g, p.b);
        }
        else if (whites == 1)
        {
            const uint8_t w = FastLEDMath::qadd8(p.ww, p.cw);
            if (is1D) segment->setPixel(along, p.r, p.g, p.b, w);
            else segment->setPixelGlobalXY(gx, gy, p.r, p.g, p.b, w);
        }
        else
        {
            if (is1D) segment->setPixel(along, p.r, p.g, p.b, p.ww, p.cw);
            else segment->setPixelGlobalXY(gx, gy, p.r, p.g, p.b, p.ww, p.cw);
        }
    }

    /** @brief Set one LED: column x, height h above the floor (outside the field: ignored) */
    void plot(int32_t x, int32_t h, uint8_t r, uint8_t g, uint8_t b) const
    {
        if (x < 0 || x >= width || h < 0 || h >= height) return;
        const uint16_t along = static_cast<uint16_t>(reverse ? height - 1 - h : h);
        if (is1D)
            segment->setPixel(along, r, g, b);
        else
            segment->setPixelGlobalXY(static_cast<uint16_t>(x), static_cast<uint16_t>(height - 1 - along), r, g, b);
    }
};
