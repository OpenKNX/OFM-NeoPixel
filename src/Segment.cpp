#include "Segment.h"
#include "OpenKNX.h"
#include "effects/Effect.h"
#include "effects/EffectPool.h"
#include "effects/EffectGrid.h"
#include <Arduino.h>
#include <stdlib.h>

// ============================================================================
// Effektkette helpers
// ============================================================================

void Segment::setVirtualBand(uint16_t totalLength, uint16_t offset)
{
    _virtualTotalLength = totalLength;
    _virtualOffset      = offset;
}

void Segment::clearVirtualBand()
{
    _virtualTotalLength = 0;
    _virtualOffset      = 0;
}

/**
 * @brief Translate virtual band index to local segment index.
 *
 * When the segment is part of an Effektkette (virtual band), effects compute
 * positions in the full virtual space [0 .. virtualTotalLength-1]. This helper
 * maps a virtual band index to a local [0 .. _virtualLength-1] index.
 *
 * Pixels that fall outside this segment’s window are silently dropped.
 */
bool Segment::translateVirtualIndex(uint16_t& index) const
{
    if (_virtualTotalLength == 0)
    {
        // Standalone: normal bounds check
        return (index < _virtualLength);
    }
    // Virtual band: translate band index → local index
    if (index < _virtualOffset) return false;
    uint16_t local = index - _virtualOffset;
    if (local >= _physicalLength) return false;
    index = local;
    return true;
}

uint16_t Segment::localToBandIndex(uint16_t local) const
{
    if (_virtualTotalLength == 0) return local;
    uint32_t band = (uint32_t)local + _virtualOffset;
    return (band >= 0xFFFF) ? 0xFFFF : (uint16_t)band;
}

/**
 * @brief Constructor
 * @param virtualStrip The parent VirtualStrip
 * @param startLed Start LED index (inclusive)
 * @param endLed End LED index (inclusive)
 */
Segment::Segment(VirtualStrip* virtualStrip, uint16_t startLed, uint16_t endLed)
    : _virtualStrip(virtualStrip),
      _startLed(startLed),
      _endLed(endLed),
      _physicalLength(endLed - startLed + 1),
      _virtualLength(endLed - startLed + 1),
      _grouping(1),
      _spacing(0),
      _offset(0),
      _reverse(false),
      _mirror(false),
      _effect(nullptr),
      _dirty(false),
      _paused(false),
    _ledState(LedState::IDLE)
{

    if (!virtualStrip)
    {
        logErrorP("Segment - virtualStrip ist nullptr!");
        return;
    }

    // Validierung
    if (startLed >= virtualStrip->getLedCount())
    {
        logErrorP("Segment - startLed (%u) >= Total (%u)!",
                  startLed, virtualStrip->getLedCount());
        return;
    }

    if (endLed >= virtualStrip->getLedCount())
    {
        logErrorP("Segment - endLed (%u) clamped to (%u)",
                  endLed, virtualStrip->getLedCount() - 1);
        _endLed = virtualStrip->getLedCount() - 1;
        _physicalLength = _endLed - _startLed + 1;
        _virtualLength = _physicalLength;
    }

    logDebugP("Segment erstellt: %u-%u (Länge=%u)", _startLed, _endLed, _physicalLength);
}

/**
 * @brief Destructor
 */
Segment::~Segment()
{
    if (_render) _render->onExit(this);
    // The pool instance stays alive; only an owned copy is destroyed and freed.
    releaseRenderEffect();
    _effect = nullptr;
}

// NEOPIXEL_EFFECT_INSTANCE_HEAP_RESERVE: heap left free for an own effect instance (effects/EffectGrid.h)

// One warning until the next successful allocation, not one per effect selection.
static bool s_instanceFallbackLogged = false;

void Segment::clearScratch()
{
    static const unsigned char zero[EFFECT_SCRATCH_SIZE] = {};
    memcpy(_state.scratch, zero, sizeof(zero));
    setEffectTime(0); // the effect time belongs to the effect's state
}

void Segment::reconstructInstance(Effect* effect)
{
    const uint8_t users = effect->_poolUsers;
    effect->reconstruct(); // same type in place: existing pointers refer to the new object
    std::launder(effect)->_poolUsers = users;
}

void Segment::resetEffectState()
{
    _state = EffectState{};
    clearScratch();

    // Per-instance effect: fresh members too, unless another segment renders with the same instance.
    if (!_render || _render->instanceSize() == 0) return;
    if (!_renderMem && _render->_poolUsers > 1) return;
    reconstructInstance(_render);
}

void Segment::enterEffect()
{
    if (_render) _render->onEnter(this);
}

void Segment::assignEffect(Effect* effect)
{
    if (effect == _effect)
    {
        // A segment that shares for lack of heap retries its own instance on re-selection.
        if (_sharedFallback && allocateOwnInstance())
        {
            _effect->_poolUsers--;
            _sharedFallback = false;
        }
        return;
    }
    releaseRenderEffect();
    _effect = effect;
    clearScratch();
    acquireRenderEffect();
}

bool Segment::allocateOwnInstance()
{
    const size_t size = _effect->instanceSize();
    const int freeHeap = freeMemory();
    void* mem = nullptr;
    if (freeHeap > 0 && (size_t)freeHeap >= size + NEOPIXEL_EFFECT_INSTANCE_HEAP_RESERVE)
        mem = malloc(size); // malloc returns nullptr on all targets; nothrow new aborts on arduino-pico
    if (!mem)
    {
        if (!s_instanceFallbackLogged)
            logWarningP("Effect '%s': no own instance (%u B, free heap %d B), shares the instance of another segment",
                        _effect->getName(), (unsigned)size, freeHeap);
        s_instanceFallbackLogged = true;
        return false;
    }
    s_instanceFallbackLogged = false;
    _render = _effect->constructAt(mem);
    _renderMem = mem;
    return true;
}

void Segment::acquireRenderEffect()
{
    _render = _effect;
    _renderMem = nullptr;
    _sharedFallback = false;
    if (!_effect) return;
    if (_effect->instanceSize() == 0) return; // member-free effect: one instance serves all segments

    if (_effect->_poolUsers == 0)
    {
        // Free pool instance: this segment renders with it, from a fresh state.
        reconstructInstance(_effect);
        _effect->_poolUsers = 1;
        return;
    }

    // The pool instance renders another segment: own instance, allocated at selection, never per frame.
    if (allocateOwnInstance()) return;
    _effect->_poolUsers++;
    _sharedFallback = true;
}

void Segment::releaseRenderEffect()
{
    if (_renderMem)
    {
        _render->~Effect(); // virtual destructor of the most-derived type
        free(_renderMem);
    }
    else if (_render && _render->instanceSize() > 0 && _render->_poolUsers > 0)
    {
        _render->_poolUsers--;
    }
    _render = nullptr;
    _renderMem = nullptr;
    _sharedFallback = false;
}

/**
 * @brief Set effect
 * @param effect Pool instance of the effect (EffectPool)
 * @note Re-selecting the current effect keeps its scratch state and instance; initializeDefaults resets them, except the members of a pool instance shared for lack of heap. A segment sharing for lack of heap gets a fresh own instance if the heap allows it now.
 */
void Segment::setEffect(Effect* effect, bool initializeDefaults)
{
    if (_render) _render->onExit(this);
    assignEffect(effect);

    // Initialize parameters and state only for callers explicitly requesting a
    // brand-new default configuration. Cue starts reset state before setEffect().
    if (_effect && initializeDefaults)
    {
        _effect->initializeDefaults(this);
        resetEffectState();
    }

    if (_render) _render->onEnter(this);
}

void Segment::clearEffect()
{
    if (_render) _render->onExit(this);
    assignEffect(nullptr);
}

bool Segment::isEffectDone() const
{
    return _render && _render->isDone(this);
}

void Segment::resume()
{
    const bool wasPaused = _paused;
    _paused = false;
    if (wasPaused && _render) _render->onResume(this);
}

/**
 * @brief Set pixel (RGB)
 * @param index Virtual pixel index within the segment (accounts for grouping/spacing)
 * @param r Red component (0-255)
 * @param g Green component (0-255)
 * @param b Blue component (0-255)
 * @return true on success, false on failure
 */
bool Segment::setPixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b)
{
    if (!_virtualStrip || !translateVirtualIndex(index))
    {
        return false;
    }

    // NOTE: HCL is now applied via VirtualStrip::PixelTransformCallback during syncToPhysical()
    // This ensures 1× Kelvin calculation per frame instead of per-pixel

    // Apply segment brightness (gamma correction happens later in PhysicalStrip)
    if (_config.brightness < 255)
    {
        r = (r * _config.brightness + 127) / 255;
        g = (g * _config.brightness + 127) / 255;
        b = (b * _config.brightness + 127) / 255;
    }

    _dirty = true;

    // Map virtual index to physical index, handling reverse and mirror
    uint16_t mappedIndex = index;

    // Handle reverse direction
    if (_reverse)
    {
        mappedIndex = _virtualLength - 1 - index;
    }

    // Calculate physical start position for this virtual pixel
    uint16_t physicalStart = mapVirtualToPhysical(mappedIndex);

    // Set all LEDs in the group to the same color
    for (uint16_t g_idx = 0; g_idx < _grouping && (physicalStart + g_idx) < _physicalLength; g_idx++)
    {
        uint16_t virtualStripIndex = _startLed + physicalStart + g_idx;
        _virtualStrip->setPixel(virtualStripIndex, r, g, b);
    }

    // Handle mirror: also set the mirrored position
    if (_mirror && _virtualLength > 1)
    {
        uint16_t mirrorIndex = _virtualLength - 1 - mappedIndex;
        if (mirrorIndex != mappedIndex) // Don't double-set center pixel
        {
            uint16_t mirrorPhysicalStart = mapVirtualToPhysical(mirrorIndex);
            for (uint16_t g_idx = 0; g_idx < _grouping && (mirrorPhysicalStart + g_idx) < _physicalLength; g_idx++)
            {
                uint16_t virtualStripIndex = _startLed + mirrorPhysicalStart + g_idx;
                _virtualStrip->setPixel(virtualStripIndex, r, g, b);
            }
        }
    }

    return true;
}

/**
 * @brief Set pixel (RGBW)
 * @param index Virtual pixel index within the segment (accounts for grouping/spacing)
 * @param r Red component (0-255)
 * @param g Green component (0-255)
 * @param b Blue component (0-255)
 * @param w White component (0-255)
 * @return true on success, false on failure
 */
bool Segment::setPixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b, uint8_t w)
{
    if (!_virtualStrip || !translateVirtualIndex(index))
    {
        return false;
    }

    // NOTE: HCL is now applied via VirtualStrip::PixelTransformCallback during syncToPhysical()
    // This ensures 1× Kelvin calculation per frame instead of per-pixel

    // Apply segment brightness (gamma correction happens later in PhysicalStrip)
    if (_config.brightness < 255)
    {
        r = (r * _config.brightness + 127) / 255;
        g = (g * _config.brightness + 127) / 255;
        b = (b * _config.brightness + 127) / 255;
        w = (w * _config.brightness + 127) / 255;
    }

    _dirty = true;

    // Map virtual index to physical index, handling reverse
    uint16_t mappedIndex = index;
    if (_reverse)
    {
        mappedIndex = _virtualLength - 1 - index;
    }

    // Calculate physical start position for this virtual pixel
    uint16_t physicalStart = mapVirtualToPhysical(mappedIndex);

    // Set all LEDs in the group to the same color
    for (uint16_t g_idx = 0; g_idx < _grouping && (physicalStart + g_idx) < _physicalLength; g_idx++)
    {
        uint16_t virtualStripIndex = _startLed + physicalStart + g_idx;
        _virtualStrip->setPixel(virtualStripIndex, r, g, b, w);
    }

    // Handle mirror: also set the mirrored position
    if (_mirror && _virtualLength > 1)
    {
        uint16_t mirrorIndex = _virtualLength - 1 - mappedIndex;
        if (mirrorIndex != mappedIndex)
        {
            uint16_t mirrorPhysicalStart = mapVirtualToPhysical(mirrorIndex);
            for (uint16_t g_idx = 0; g_idx < _grouping && (mirrorPhysicalStart + g_idx) < _physicalLength; g_idx++)
            {
                uint16_t virtualStripIndex = _startLed + mirrorPhysicalStart + g_idx;
                _virtualStrip->setPixel(virtualStripIndex, r, g, b, w);
            }
        }
    }

    return true;
}

/**
 * @brief Set pixel (RGBCCT - 5 channel)
 * @param index Virtual pixel index within the segment (accounts for grouping/spacing)
 * @param r Red component (0-255)
 * @param g Green component (0-255)
 * @param b Blue component (0-255)
 * @param ww Warm White component (0-255)
 * @param cw Cool White component (0-255)
 * @return true on success, false on failure
 */
bool Segment::setPixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b, uint8_t ww, uint8_t cw)
{
    if (!_virtualStrip || !translateVirtualIndex(index))
    {
        return false;
    }

    // NOTE: HCL is now applied via VirtualStrip::PixelTransformCallback during syncToPhysical()
    // This ensures 1× Kelvin calculation per frame instead of per-pixel

    // Apply segment brightness (gamma correction happens later in PhysicalStrip)
    if (_config.brightness < 255)
    {
        r = (r * _config.brightness + 127) / 255;
        g = (g * _config.brightness + 127) / 255;
        b = (b * _config.brightness + 127) / 255;
        ww = (ww * _config.brightness + 127) / 255;
        cw = (cw * _config.brightness + 127) / 255;
    }

    _dirty = true;

    // Map virtual index to physical index, handling reverse
    uint16_t mappedIndex = index;
    if (_reverse)
    {
        mappedIndex = _virtualLength - 1 - index;
    }

    // Calculate physical start position for this virtual pixel
    uint16_t physicalStart = mapVirtualToPhysical(mappedIndex);

    // Set all LEDs in the group to the same color
    for (uint16_t g_idx = 0; g_idx < _grouping && (physicalStart + g_idx) < _physicalLength; g_idx++)
    {
        uint16_t virtualStripIndex = _startLed + physicalStart + g_idx;
        _virtualStrip->setPixel(virtualStripIndex, r, g, b, ww, cw);
    }

    // Handle mirror: also set the mirrored position
    if (_mirror && _virtualLength > 1)
    {
        uint16_t mirrorIndex = _virtualLength - 1 - mappedIndex;
        if (mirrorIndex != mappedIndex)
        {
            uint16_t mirrorPhysicalStart = mapVirtualToPhysical(mirrorIndex);
            for (uint16_t g_idx = 0; g_idx < _grouping && (mirrorPhysicalStart + g_idx) < _physicalLength; g_idx++)
            {
                uint16_t virtualStripIndex = _startLed + mirrorPhysicalStart + g_idx;
                _virtualStrip->setPixel(virtualStripIndex, r, g, b, ww, cw);
            }
        }
    }

    return true;
}

/**
 * @brief Set all pixels - RGB
 * @param r Red component (0-255)
 * @param g Green component (0-255)
 * @param b Blue component (0-255)
 */
void Segment::setAll(uint8_t r, uint8_t g, uint8_t b)
{
    if (!_virtualStrip) return;

    // In virtual band mode setPixel expects band indices — iterate our window
    uint16_t start = (_virtualTotalLength > 0) ? _virtualOffset : 0;
    uint16_t count = (_virtualTotalLength > 0) ? _physicalLength : _virtualLength;
    for (uint16_t i = 0; i < count; i++)
    {
        setPixel(start + i, r, g, b);
    }
}

/**
 * @brief Set all pixels - RGBW
 * @param r Red component (0-255)
 * @param g Green component (0-255)
 * @param b Blue component (0-255)
 * @param w White component (0-255)
 */
void Segment::setAll(uint8_t r, uint8_t g, uint8_t b, uint8_t w)
{
    if (!_virtualStrip) return;

    uint16_t start = (_virtualTotalLength > 0) ? _virtualOffset : 0;
    uint16_t count = (_virtualTotalLength > 0) ? _physicalLength : _virtualLength;
    for (uint16_t i = 0; i < count; i++)
    {
        setPixel(start + i, r, g, b, w);
    }
}

/**
 * @brief Set all pixels - RGBCCT (5 channel)
 * @param r Red component (0-255)
 * @param g Green component (0-255)
 * @param b Blue component (0-255)
 * @param ww Warm White component (0-255)
 * @param cw Cool White component (0-255)
 */
void Segment::setAll(uint8_t r, uint8_t g, uint8_t b, uint8_t ww, uint8_t cw)
{
    if (!_virtualStrip) return;

    uint16_t start = (_virtualTotalLength > 0) ? _virtualOffset : 0;
    uint16_t count = (_virtualTotalLength > 0) ? _physicalLength : _virtualLength;
    for (uint16_t i = 0; i < count; i++)
    {
        setPixel(start + i, r, g, b, ww, cw);
    }
}

/**
 * @brief Clear all pixels - RGB
 */
void Segment::clear()
{
    setAll(0, 0, 0);
}

/**
 * @brief Clear all pixels - RGBW
 */
void Segment::clearAll()
{
    setAll(0, 0, 0, 0);
}

/**
 * @brief Get pixel - RGB
 * @param index Pixel index within the segment
 * @param r Reference to store Red component (0-255)
 * @param g Reference to store Green component (0-255)
 * @param b Reference to store Blue component (0-255)
 * @return true on success, false on failure
 */
bool Segment::getPixel(uint16_t index, uint8_t& r, uint8_t& g, uint8_t& b) const
{
    // In band mode, index is a band index (may exceed local length) — translated below
    if (!_virtualStrip || (_virtualTotalLength == 0 && index >= _virtualLength))
    {
        return false;
    }

    // In virtual band mode, translate back to local index for reading
    uint16_t localIdx = index;
    if (_virtualTotalLength > 0)
    {
        if (index < _virtualOffset || index >= _virtualOffset + _physicalLength) { r = g = b = 0; return false; }
        localIdx = index - _virtualOffset;
    }
    uint16_t physicalStart = mapVirtualToPhysical(localIdx);
    uint16_t virtualStripIndex = _startLed + physicalStart;
    return _virtualStrip->getPixel(virtualStripIndex, r, g, b);
}

/**
 * @brief Get pixel - RGBW
 * @param index Pixel index within the segment
 * @param r Reference to store Red component (0-255)
 * @param g Reference to store Green component (0-255)
 * @param b Reference to store Blue component (0-255)
 * @param w Reference to store White component (0-255)
 * @return true on success, false on failure
 */
bool Segment::getPixel(uint16_t index, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& w) const
{
    // In band mode, index is a band index (may exceed local length) — translated below
    if (!_virtualStrip || (_virtualTotalLength == 0 && index >= _virtualLength))
    {
        return false;
    }

    uint16_t localIdx = index;
    if (_virtualTotalLength > 0)
    {
        if (index < _virtualOffset || index >= _virtualOffset + _physicalLength) { r = g = b = w = 0; return false; }
        localIdx = index - _virtualOffset;
    }
    uint16_t physicalStart = mapVirtualToPhysical(localIdx);
    uint16_t virtualStripIndex = _startLed + physicalStart;
    return _virtualStrip->getPixel(virtualStripIndex, r, g, b, w);
}

/**
 * @brief Get pixel - RGBCCT (5 channel)
 * @param index Pixel index within the segment
 * @param r Reference to store Red component (0-255)
 * @param g Reference to store Green component (0-255)
 * @param b Reference to store Blue component (0-255)
 * @param ww Reference to store Warm White component (0-255)
 * @param cw Reference to store Cool White component (0-255)
 * @return true on success, false on failure
 */
bool Segment::getPixel(uint16_t index, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& ww, uint8_t& cw) const
{
    // In band mode, index is a band index (may exceed local length) — translated below
    if (!_virtualStrip || (_virtualTotalLength == 0 && index >= _virtualLength))
    {
        return false;
    }

    uint16_t localIdx = index;
    if (_virtualTotalLength > 0)
    {
        if (index < _virtualOffset || index >= _virtualOffset + _physicalLength) { r = g = b = ww = cw = 0; return false; }
        localIdx = index - _virtualOffset;
    }

    // Map virtual index to physical, considering grouping/spacing
    uint16_t physicalStart = mapVirtualToPhysical(localIdx);
    uint16_t virtualStripIndex = _startLed + physicalStart;
    return _virtualStrip->getPixel(virtualStripIndex, r, g, b, ww, cw);
}

/**
 * @brief Update Segment (calls the rendering effect instance)
 * @param deltaTime Time difference since last update in ms
 */
void Segment::update(uint32_t deltaTime)
{
    // Skip update when paused
    if (_paused)
    {
        return;
    }

    if (!_render || !_virtualStrip)
    {
        return; // No effect or no virtual strip
    }

    // Effect time before the render, so the effect sees this frame's time; a stall does not jump the picture
    const uint32_t timeStep = deltaTime > 1000u ? 1000u : deltaTime;
    const uint32_t timeFrac = _effectTimeFrac + timeStep * _render->timeScale(this);
    _effectTime += timeFrac >> 7;
    _effectTimeFrac = static_cast<uint8_t>(timeFrac & 127u);

    // Route to dimensionally appropriate update function:
    // - 3D segment + effect supports 3D → update3D()
    // - 2D segment + effect supports 2D → update2D()
    // - All others (1D, or effect doesn't support higher dim) → update()
    //   update2D/3D default to update() so 1D effects still work on 2D segments.
    // - Effect without 1D support on a segment without its geometry → Solid (its update() draws nothing)
    if (_geo.is3D() && _render->supports3D())
        _render->update3D(this, deltaTime);
    else if (_geo.is2D() && _render->supports2D())
        _render->update2D(this, deltaTime);
    else if (_render->getCapabilities() & Effect::DIM_1D)
        _render->update(this, deltaTime);
    else if (Effect* solid = EffectPool::getSolid())
        solid->update(this, deltaTime);

    // Virtual strip is marked as dirty by setPixel() calls
}

/**
 * Stop effect (pause and clear pixels)
 */
void Segment::stop()
{
    _paused = true;
    clear();
}

// ============================================================================
// Grouping & Spacing Implementation
// ============================================================================

/**
 * @brief Set grouping - how many physical LEDs show the same color
 * @param grouping Number of LEDs per group (1 = no grouping, default)
 */
void Segment::setGrouping(uint16_t grouping)
{
    _grouping = (grouping > 0) ? grouping : 1;
    recalculateVirtualLength();
}

/**
 * @brief Set spacing - how many LEDs to skip (turn off) between groups
 * @param spacing Number of LEDs to skip (0 = no spacing, default)
 */
void Segment::setSpacing(uint16_t spacing)
{
    _spacing = spacing;
    recalculateVirtualLength();
}

/**
 * @brief Recalculate virtual length based on grouping and spacing
 *
 * Virtual length = how many "logical pixels" the effect sees
 * Physical length = actual number of LEDs
 *
 * Example: 12 physical LEDs with grouping=2, spacing=1
 *   Pattern: [GG_GG_GG_GG_] where G=group, _=spacing
 *   Groups fit = 12 / (2+1) = 4 groups
 *   Virtual length = 4 (effect sees 4 logical pixels)
 */
void Segment::recalculateVirtualLength()
{
    if (_grouping == 1 && _spacing == 0)
    {
        // No grouping/spacing - virtual = physical
        _virtualLength = _physicalLength;
    }
    else
    {
        // Calculate how many complete groups fit in physical length
        uint16_t stepSize = _grouping + _spacing;
        _virtualLength = (_physicalLength + _spacing) / stepSize; // Round up for partial groups

        if (_virtualLength == 0)
        {
            _virtualLength = 1; // At least 1 virtual pixel
        }
    }

    logDebugP("Segment recalculated: physical=%u, virtual=%u (group=%u, space=%u)",
              _physicalLength, _virtualLength, _grouping, _spacing);
}

/**
 * @brief Map virtual pixel index to physical LED start position
 * @param virtualIndex The virtual pixel index (0 to virtualLength-1)
 * @return The physical LED index where this virtual pixel starts
 *
 * Example: grouping=2, spacing=1, virtualIndex=2, offset=0
 *   Physical pattern: [GG_GG_GG_GG_]
 *                      01 23 45 67   <- physical indices
 *                      0  1  2  3    <- virtual indices
 *   virtualIndex=2 maps to physical=6
 *
 * With offset=3: the effect starts 3 LEDs into the segment
 */
uint16_t Segment::mapVirtualToPhysical(uint16_t virtualIndex) const
{
    uint16_t physicalIndex;

    if (_grouping == 1 && _spacing == 0)
    {
        // No grouping/spacing - direct mapping
        physicalIndex = virtualIndex;
    }
    else
    {
        // Calculate physical start position for this virtual pixel
        uint16_t stepSize = _grouping + _spacing;
        physicalIndex = virtualIndex * stepSize;
    }

    // Apply offset with wrap-around
    if (_offset > 0 && _physicalLength > 0)
    {
        physicalIndex = (physicalIndex + _offset) % _physicalLength;
    }

    return physicalIndex;
}

// ============================================================================
// 2D / 3D Matrix Geometry
// ============================================================================

bool Segment::setGeometry(uint16_t width, uint16_t height, LedTopology t)
{
    return setGeometry(width, height, 0, t);
}

bool Segment::setGeometry(uint16_t width, uint16_t height, uint8_t depth, LedTopology t)
{
    // Full-frame 2D effects loop over width x height (no effect loops over depth): bound it by the segment
    // length, at least by the former 8-bit maximum 255 x 255 (a matrix larger than its segment is clipped, as before).
    static constexpr uint32_t LEGACY_MAX_CELLS = 255UL * 255UL;
    const uint32_t cells = static_cast<uint32_t>(width) * height;
    const uint32_t maxCells = (_physicalLength > LEGACY_MAX_CELLS) ? _physicalLength : LEGACY_MAX_CELLS;
    if (cells > maxCells)
    {
        logErrorP("Segment - matrix %ux%u (%lu cells) exceeds the limit %lu, stays 1D",
                  (unsigned)width, (unsigned)height, (unsigned long)cells, (unsigned long)maxCells);
        clearGeometry();
        return false;
    }
    _geo.width    = width;
    _geo.height   = height;
    _geo.depth    = depth;
    _geo.topology = t;
    return true;
}

/**
 * @brief Convert 2D coordinates to a linear segment index.
 *
 * Supports ROWS_SERPENTINE (default), ROWS_LINEAR,
 * COLS_SERPENTINE, COLS_LINEAR.
 *
 * Returns 0xFFFF for out-of-bounds or missing geometry.
 */
uint16_t Segment::xyToIndex(uint16_t x, uint16_t y) const
{
    if (_geo.is1D()) return 0xFFFF;
    if (x >= _geo.width || y >= _geo.height) return 0xFFFF;

    // 32 bit: width x height can exceed 16 bit before the segment-length check below.
    const uint32_t w = _geo.width;
    const uint32_t h = _geo.height;
    uint32_t index;
    switch (_geo.topology)
    {
        case LedTopology::ROWS_SERPENTINE:
            // Even rows left→right, odd rows right→left
            if ((y & 1) == 0)
                index = y * w + x;
            else
                index = y * w + (w - 1 - x);
            break;

        case LedTopology::ROWS_LINEAR:
            index = y * w + x;
            break;

        case LedTopology::COLS_SERPENTINE:
            // Even columns top→bottom, odd columns bottom→top
            if ((x & 1) == 0)
                index = x * h + y;
            else
                index = x * h + (h - 1 - y);
            break;

        case LedTopology::COLS_LINEAR:
            index = x * h + y;
            break;

        case LedTopology::COLS_LINEAR_TILED:
        case LedTopology::COLS_SERP_TILED:
        {
            // Generic tiled panel-chain mapping:
            // - Data is chained panel-by-panel (tile-major)
            // - Inside each panel, columns are wired top->bottom (linear or serpentine)
            // Tile block height is configured via matrix depth (for this topology only).
            uint32_t tileH = _geo.depth;
            if (tileH == 0) tileH = h;
            if (tileH > h) tileH = h;

            uint32_t panel = y / tileH;
            uint32_t yInTile = y % tileH;

            if (_geo.topology == LedTopology::COLS_SERP_TILED && (x & 1) != 0)
            {
                yInTile = tileH - 1 - yInTile;
            }

            const uint32_t panelSize = w * tileH;
            index = panel * panelSize + x * tileH + yInTile;
            break;
        }

        default:
            index = y * w + x;
            break;
    }

    if (index >= _physicalLength) return 0xFFFF;
    return static_cast<uint16_t>(index);
}

/**
 * @brief Convert 3D coordinates to a linear segment index.
 *
 * Layout: z-layers stacked after each other, each layer uses xyToIndex().
 * Returns 0xFFFF for out-of-bounds or missing geometry.
 */
uint16_t Segment::xyzToIndex(uint16_t x, uint16_t y, uint8_t z) const
{
    if (!_geo.is3D()) return 0xFFFF;
    if (z >= _geo.depth) return 0xFFFF;
    if (x >= _geo.width || y >= _geo.height) return 0xFFFF;

    const uint32_t w = _geo.width;
    const uint32_t layerSize = w * _geo.height;

    // Each layer is wired as serpentine rows.
    uint32_t xyIdx;
    if ((y & 1) == 0)
        xyIdx = static_cast<uint32_t>(y) * w + x;
    else
        xyIdx = static_cast<uint32_t>(y) * w + (w - 1 - x);

    const uint32_t index = z * layerSize + xyIdx;
    if (index >= _physicalLength) return 0xFFFF;
    return static_cast<uint16_t>(index);
}

bool Segment::setPixelXY(uint16_t x, uint16_t y, uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t idx = xyToIndex(x, y);
    if (idx == 0xFFFF) return false;
    idx = localToBandIndex(idx);
    if (idx == 0xFFFF) return false;
    return setPixel(idx, r, g, b);
}

bool Segment::setPixelXY(uint16_t x, uint16_t y, uint8_t r, uint8_t g, uint8_t b, uint8_t w)
{
    uint16_t idx = xyToIndex(x, y);
    if (idx == 0xFFFF) return false;
    idx = localToBandIndex(idx);
    if (idx == 0xFFFF) return false;
    return setPixel(idx, r, g, b, w);
}

bool Segment::setPixelXY(uint16_t x, uint16_t y, uint8_t r, uint8_t g, uint8_t b, uint8_t ww, uint8_t cw)
{
    uint16_t idx = xyToIndex(x, y);
    if (idx == 0xFFFF) return false;
    idx = localToBandIndex(idx);
    if (idx == 0xFFFF) return false;
    return setPixel(idx, r, g, b, ww, cw);
}

bool Segment::getPixelXY(uint16_t x, uint16_t y, uint8_t& r, uint8_t& g, uint8_t& b) const
{
    uint16_t idx = xyToIndex(x, y);
    if (idx != 0xFFFF) idx = localToBandIndex(idx);
    if (idx == 0xFFFF) { r = g = b = 0; return false; }
    return getPixel(idx, r, g, b);
}

bool Segment::isDistributed2D() const
{
    if (_geo.is1D() || _geo.width == 0 || _geo.height == 0 || _virtualTotalLength <= _physicalLength) return false;
    // Panels of equal height side by side along the band: band and offset in whole columns, panel inside the band
    if ((_virtualTotalLength % _geo.height) != 0 || (_virtualOffset % _geo.height) != 0) return false;
    return static_cast<uint32_t>(_virtualOffset / _geo.height) + getPanelColumns() <= _virtualTotalLength / _geo.height;
}

uint16_t Segment::getPanelColumns() const
{
    if (_geo.is1D() || _geo.height == 0) return 0;
    // LEDs per column step of xyToIndex(): column wiring h, tiled the tile height (depth, 0 or above h = h), rows 1;
    // a geometry wider than the segment has min(width, ceil(LEDs / step)) columns with LEDs
    uint32_t step = 1;
    if (_geo.topology == LedTopology::COLS_LINEAR || _geo.topology == LedTopology::COLS_SERPENTINE)
        step = _geo.height;
    else if (_geo.topology == LedTopology::COLS_LINEAR_TILED || _geo.topology == LedTopology::COLS_SERP_TILED)
        step = (_geo.depth == 0 || _geo.depth > _geo.height) ? _geo.height : _geo.depth;
    const uint32_t ledColumns = (static_cast<uint32_t>(_physicalLength) + step - 1) / step;
    return static_cast<uint16_t>(ledColumns < _geo.width ? ledColumns : _geo.width);
}

uint16_t Segment::getRenderWidth() const
{
    if (_geo.is1D()) return _virtualLength;

    // Distributed 2D across a virtual band: derive global width from band length and local panel height.
    if (isDistributed2D()) return _virtualTotalLength / _geo.height;

    return _geo.width;
}

uint16_t Segment::getRenderHeight() const
{
    if (_geo.is1D()) return 1;
    return _geo.height;
}

bool Segment::mapGlobalXYToLocal(uint16_t x, uint16_t y, uint16_t& localX, uint16_t& localY) const
{
    if (_geo.is1D() || _geo.width == 0 || _geo.height == 0)
    {
        return false;
    }

    // Standalone/local matrix path; also a band that does not split into panels of this height (getRenderWidth)
    if (!isDistributed2D())
    {
        if (x >= _geo.width || y >= _geo.height) return false;
        localX = x;
        localY = y;
        return true;
    }

    // Distributed 2D path over virtual band.
    // Convention: panels of equal height are arranged SIDE BY SIDE along the band.
    // Global matrix = (totalLength / height) columns × height rows.
    // virtualOffset = LEDs before this panel → panelStartX = virtualOffset / height.
    const uint16_t globalWidth = _virtualTotalLength / _geo.height;
    if (x >= globalWidth || y >= _geo.height)
    {
        return false;
    }

    const uint16_t panelStartX = _virtualOffset / _geo.height;
    if (x < panelStartX)
    {
        return false;
    }

    const uint16_t lx = x - panelStartX;
    if (lx >= _geo.width)
    {
        return false;
    }

    localX = lx;
    localY = y;
    return true;
}

bool Segment::setPixelGlobalXY(uint16_t x, uint16_t y, uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t localX = 0;
    uint16_t localY = 0;
    if (!mapGlobalXYToLocal(x, y, localX, localY))
    {
        return false;
    }
    return setPixelXY(localX, localY, r, g, b);
}

bool Segment::setPixelGlobalXY(uint16_t x, uint16_t y, uint8_t r, uint8_t g, uint8_t b, uint8_t w)
{
    uint16_t localX = 0;
    uint16_t localY = 0;
    if (!mapGlobalXYToLocal(x, y, localX, localY))
    {
        return false;
    }
    return setPixelXY(localX, localY, r, g, b, w);
}

bool Segment::setPixelGlobalXY(uint16_t x, uint16_t y, uint8_t r, uint8_t g, uint8_t b, uint8_t ww, uint8_t cw)
{
    uint16_t localX = 0;
    uint16_t localY = 0;
    if (!mapGlobalXYToLocal(x, y, localX, localY))
    {
        return false;
    }
    return setPixelXY(localX, localY, r, g, b, ww, cw);
}

bool Segment::setPixelXYZ(uint16_t x, uint16_t y, uint8_t z, uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t idx = xyzToIndex(x, y, z);
    if (idx == 0xFFFF) return false;
    idx = localToBandIndex(idx);
    if (idx == 0xFFFF) return false;
    return setPixel(idx, r, g, b);
}
