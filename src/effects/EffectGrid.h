/**
 * @file EffectGrid.h
 * @brief Heap buffer and simulation grid of an effect instance, sized to the segment geometry
 *
 * An effect with a cell field (heat, life, trail, playfield) sizes it to the matrix instead of a
 * fixed maximum: one cell per LED while the heap allows it, otherwise scale x scale LEDs per cell.
 * The buffer is (re)allocated only when the geometry changes, never per frame, and freed with the
 * effect instance.
 *
 * @copyright Copyright (c) 2025 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include "../Segment.h"
#include "OpenKNX.h"
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Heap left free when an effect allocates per-segment memory (own instance or cell buffer).
// OFM-FileTransferModule allocates ~43.7 KiB for the ESP gzip OTA unpack and ~38 KiB for the delta update.
// freeMemory() reports the total free heap, not the largest free block.
#ifndef NEOPIXEL_EFFECT_INSTANCE_HEAP_RESERVE
    #define NEOPIXEL_EFFECT_INSTANCE_HEAP_RESERVE (48u * 1024u)
#endif

/**
 * @brief Zeroed heap buffer owned by an effect instance; grows, never shrinks, freed in the destructor
 */
class EffectBuffer
{
  public:
    EffectBuffer() = default;
    ~EffectBuffer() { free(_data); }
    EffectBuffer(const EffectBuffer&) = delete;
    EffectBuffer& operator=(const EffectBuffer&) = delete;

    /** @brief Bytes reserve() can grant now: the own block, or more when the free heap keeps NEOPIXEL_EFFECT_INSTANCE_HEAP_RESERVE */
    size_t available() const
    {
        const int freeHeap = freeMemory() + static_cast<int>(_size); // the old block is freed first
        const size_t grow = freeHeap > static_cast<int>(NEOPIXEL_EFFECT_INSTANCE_HEAP_RESERVE)
                                ? static_cast<size_t>(freeHeap) - NEOPIXEL_EFFECT_INSTANCE_HEAP_RESERVE
                                : 0;
        return grow > _size ? grow : _size;
    }

    /**
     * @brief Make at least bytes available and zero them
     * @return false when the free heap minus NEOPIXEL_EFFECT_INSTANCE_HEAP_RESERVE does not allow it
     */
    bool reserve(size_t bytes)
    {
        if (bytes > _size)
        {
            const int freeHeap = freeMemory() + static_cast<int>(_size); // the old block is freed first
            if (freeHeap <= 0 || static_cast<size_t>(freeHeap) < bytes + NEOPIXEL_EFFECT_INSTANCE_HEAP_RESERVE)
                return false;
            free(_data);
            _data = nullptr;
            _size = 0;
            _data = static_cast<uint8_t*>(malloc(bytes)); // nothrow new aborts on arduino-pico
            if (!_data) return false;
            _size = bytes;
        }
        if (bytes) memset(_data, 0, bytes);
        return true;
    }

    uint8_t* data() { return _data; }
    const uint8_t* data() const { return _data; }
    size_t size() const { return _size; }

  private:
    uint8_t* _data = nullptr;
    size_t _size = 0;
};

/**
 * @brief Cell grid of a matrix: one cell per LED, or scale x scale LEDs per cell when the heap is short
 */
struct EffectGrid
{
    uint16_t width = 0;        ///< cells per row (0 = no grid)
    uint16_t height = 0;       ///< cell rows
    uint16_t scale = 1;        ///< LEDs per cell edge
    uint16_t matrixWidth = 0;  ///< matrix the grid was fitted to
    uint16_t matrixHeight = 0;

    bool valid() const { return width != 0 && height != 0; }
    bool fitsMatrix(uint16_t mw, uint16_t mh) const { return mw == matrixWidth && mh == matrixHeight; }
    size_t cells() const { return static_cast<size_t>(width) * height; }

    /**
     * @brief Fit the finest grid whose memory the buffer can hold
     * @param bytesPerCell, bytesPerColumn, bytesPerRow Memory of the effect for that grid
     * @param minCells Smallest usable grid edge
     * @return false (width 0) when not even the coarsest usable grid fits
     */
    bool fit(EffectBuffer& buffer, uint16_t mw, uint16_t mh, size_t bytesPerCell, size_t bytesPerColumn = 0,
             size_t bytesPerRow = 0, uint16_t minCells = 2)
    {
        matrixWidth = mw;
        matrixHeight = mh;
        width = height = 0;
        scale = 1;
        const uint16_t longest = mw > mh ? mw : mh;
        const size_t budget = buffer.available(); // one heap query; reserve() checks again
        for (uint16_t s = 1; s <= longest; s++)
        {
            const uint16_t w = static_cast<uint16_t>((mw + s - 1) / s);
            const uint16_t h = static_cast<uint16_t>((mh + s - 1) / s);
            if (w < minCells || h < minCells) break;
            const size_t bytes = static_cast<size_t>(w) * h * bytesPerCell + w * bytesPerColumn + h * bytesPerRow;
            if (bytes <= budget && buffer.reserve(bytes))
            {
                width = w;
                height = h;
                scale = s;
                return true;
            }
        }
        return false;
    }

    /** @brief Paint one cell: its LED block, clipped to the matrix */
    void fillCell(Segment* segment, uint16_t cx, uint16_t cy, uint8_t r, uint8_t g, uint8_t b) const
    {
        if (scale == 1)
        {
            segment->setPixelXY(cx, cy, r, g, b);
            return;
        }
        const uint32_t x0 = static_cast<uint32_t>(cx) * scale, y0 = static_cast<uint32_t>(cy) * scale;
        for (uint32_t y = y0; y < y0 + scale && y < matrixHeight; y++)
            for (uint32_t x = x0; x < x0 + scale && x < matrixWidth; x++)
                segment->setPixelXY(static_cast<uint16_t>(x), static_cast<uint16_t>(y), r, g, b);
    }
};
