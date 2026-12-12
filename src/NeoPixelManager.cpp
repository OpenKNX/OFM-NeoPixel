#include "NeoPixelManager.h"
#include "OpenKNX/Log/Logger.h"
#include <Arduino.h>

namespace
{
/**
 * @brief Brightness scale for one power budget.
 * @note 1.0 up to the threshold, then linear down to minBrightnessPct at the limit; above the
 *       limit 95 % of it, but never brighter than the curve reaches at the limit.
 */
float ablScale(uint32_t requestedMa, uint32_t limitMa, uint8_t thresholdPct, uint8_t minBrightnessPct)
{
    if (limitMa == 0) return 1.0f;
    if (minBrightnessPct > 100) minBrightnessPct = 100;
    const uint32_t thresholdMa = (limitMa * thresholdPct) / 100;
    if (requestedMa <= thresholdMa) return 1.0f;

    // With threshold >= 100 % there is no soft zone: full brightness up to the limit
    const float atLimit = (thresholdMa < limitMa) ? minBrightnessPct / 100.0f : 1.0f;
    if (requestedMa > limitMa)
    {
        const float hard = (float)((limitMa * 95) / 100) / (float)requestedMa;
        return (hard < atLimit) ? hard : atLimit;
    }
    // thresholdMa < requestedMa <= limitMa, so limitMa > thresholdMa here
    const float exceed = (float)(requestedMa - thresholdMa) / (float)(limitMa - thresholdMa);
    return 1.0f - exceed * (1.0f - atLimit);
}

/** @brief Load in percent of the limit, clamped to 100 (0 without a limit). */
uint8_t loadPercentOf(uint32_t currentMa, uint32_t limitMa)
{
    if (limitMa == 0) return 0;
    const uint32_t pct = (currentMa * 100) / limitMa;
    return (uint8_t)(pct > 100 ? 100 : pct);
}

/** @brief Current after scaling, rounded and never above the limit (limit 0 = none). */
uint32_t scaledCurrentMa(uint32_t requestedMa, float scale, uint32_t limitMa)
{
    const uint32_t ma = (uint32_t)((float)requestedMa * scale + 0.5f);
    return (limitMa > 0 && ma > limitMa) ? limitMa : ma;
}
} // namespace

// ============================================================================
// Constructor & Destructor
// ============================================================================
/**
 * @brief Construct a new NeoPixelManager object
 */
NeoPixelManager::NeoPixelManager()
    : _initialized(false),
      _lastUpdateTime(0),
      _updateCount(0),
      _errorCount(0),
      _powerManager(5000), // Default 5A (5000mA)
      _mappingDirty(true)  // Needs initial build
{
    // Pre-allocate vectors based on configured limits to avoid reallocation overhead
    _strips.reserve(NEOPIXEL_MAX_PHYSICAL_STRIPS);
    _virtualStrips.reserve(NEOPIXEL_MAX_VIRTUAL_STRIPS);
    _segments.reserve(NEOPIXEL_MAX_SEGMENTS);

    // Set default LED profile (WS2812B)
    _powerManager.setLedProfile(LedProfiles::WS2812B);

    logDebugP("NeoPixelManager: Configured limits - Strips: %d, VirtualStrips: %d, Segments: %d (Enforcement: %s)",
              NEOPIXEL_MAX_PHYSICAL_STRIPS,
              NEOPIXEL_MAX_VIRTUAL_STRIPS,
              NEOPIXEL_MAX_SEGMENTS,
              NEOPIXEL_ENFORCE_LIMITS ? "ON" : "OFF");
}

/**
 * @brief Destroy the NeoPixelManager object
 */
NeoPixelManager::~NeoPixelManager()
{
    // Manager is the sole owner of these heap objects (add*/new hand back raw pointers).
    // Free segments first (they reference virtual strips), then virtual strips, then physical.
    for (auto seg : _segments)
        if (seg) delete seg;
    _segments.clear();
    for (auto vstrip : _virtualStrips)
        if (vstrip) delete vstrip;
    _virtualStrips.clear();
    for (auto strip : _strips)
        if (strip) delete strip;
    _strips.clear();
}

// =====================================================================
// Strip Management
// =====================================================================
/**
 * Add a new PhysicalStrip
 * @return Pointer to PhysicalStrip, nullptr on error
 * @param pin GPIO pin
 * @param ledCount Number of LEDs
 * @param protocol LED protocol (WS2812B, SK6812, APA102, etc.)
 */
PhysicalStrip* NeoPixelManager::addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol)
{
#if NEOPIXEL_ENFORCE_LIMITS
    // Check if maximum number of strips reached
    if (_strips.size() >= NEOPIXEL_MAX_PHYSICAL_STRIPS)
    {
        logDebugP("NeoPixelManager: Maximum physical strips limit reached (%d/%d)",
                  _strips.size(), NEOPIXEL_MAX_PHYSICAL_STRIPS);
        _errorCount++;
        return nullptr;
    }
#endif

    // Check if resources are available
    if (!checkResourcesAvailable(protocol))
    {
        logDebugP("NeoPixelManager: No resources available for protocol %d", (int)protocol);
        _errorCount++;
        return nullptr;
    }

    // Create new strip
    PhysicalStrip* strip = new PhysicalStrip(pin, ledCount, protocol);
    if (!strip)
    {
        _errorCount++;
        return nullptr;
    }

    _strips.push_back(strip);
    logDebugP("NeoPixelManager: Added strip at pin %d with %d LEDs", pin, ledCount);

    return strip;
}

/**
 * Overload mit expliziter Driver-Auswahl
 * @return Pointer to PhysicalStrip, nullptr on error
 * @param pin GPIO pin
 * @param ledCount Number of LEDs
 * @param protocol LED protocol (WS2812B, SK6812, APA102, etc.)
 * @param driverType Explicit driver selection (default: AUTO)
 */
PhysicalStrip* NeoPixelManager::addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol, DriverType driverType)
{
#if NEOPIXEL_ENFORCE_LIMITS
    // Check if maximum number of strips reached
    if (_strips.size() >= NEOPIXEL_MAX_PHYSICAL_STRIPS)
    {
        logDebugP("NeoPixelManager: Maximum physical strips limit reached (%d/%d)",
                  _strips.size(), NEOPIXEL_MAX_PHYSICAL_STRIPS);
        _errorCount++;
        return nullptr;
    }
#endif

    // Check if resources are available
    if (!checkResourcesAvailable(protocol))
    {
        logDebugP("NeoPixelManager: No resources available for protocol %d", (int)protocol);
        _errorCount++;
        return nullptr;
    }

    // Validations for specific driver types
    if (driverType == DriverType::SPI_PIO)
    {
#if !defined(ARDUINO_ARCH_RP2040) && !defined(PICO_RP2350)
        logDebugP("ERROR: SPI_PIO only available on RP2040/RP2350!");
        _errorCount++;
        return nullptr;
#endif
    }

    // Create new strip with explicit driver selection
    PhysicalStrip* strip = new PhysicalStrip(pin, ledCount, protocol, driverType);
    if (!strip)
    {
        logDebugP("NeoPixelManager: Could not create strip (Pin %d, Driver %d)",
                  pin, (int)driverType);
        _errorCount++;
        return nullptr;
    }

    _strips.push_back(strip);
    logDebugP("NeoPixelManager: Added strip at pin %d with %d LEDs (Driver: %d)",
              pin, ledCount, (int)driverType);

    return strip;
}

/**
 * Add a new SPI PhysicalStrip
 * @return Pointer to PhysicalStrip, nullptr on error
 * @param mosiPin MOSI GPIO pin
 * @param sckPin SCK GPIO pin
 * @param ledCount Number of LEDs
 * @param protocol LED protocol (WS2812B, SK6812, APA102, etc.)
 */
PhysicalStrip* NeoPixelManager::addSpiStrip(uint32_t mosiPin, uint32_t sckPin, uint16_t ledCount, LedProtocol protocol)
{
#if NEOPIXEL_ENFORCE_LIMITS
    // Check if maximum number of strips reached
    if (_strips.size() >= NEOPIXEL_MAX_PHYSICAL_STRIPS)
    {
        logDebugP("NeoPixelManager: Maximum physical strips limit reached (%d/%d)",
                  _strips.size(), NEOPIXEL_MAX_PHYSICAL_STRIPS);
        _errorCount++;
        return nullptr;
    }
#endif

    // Check if resources are available
    if (!checkResourcesAvailable(protocol))
    {
        logDebugP("NeoPixelManager: No resources available for SPI protocol %d", (int)protocol);
        _errorCount++;
        return nullptr;
    }

    // Create new SPI strip
    PhysicalStrip* strip = new PhysicalStrip(mosiPin, ledCount, protocol, sckPin);
    if (!strip)
    {
        _errorCount++;
        return nullptr;
    }

    _strips.push_back(strip);
    logDebugP("NeoPixelManager: Added SPI strip at MOSI=%d, SCK=%d with %d LEDs",
              mosiPin, sckPin, ledCount);

    return strip;
}

/**
 * Add a new SPI PhysicalStrip with explicit driver selection
 * @return Pointer to PhysicalStrip, nullptr on error
 * @param mosiPin MOSI GPIO pin
 * @param sckPin SCK GPIO pin
 * @param ledCount Number of LEDs
 * @param protocol LED protocol (WS2812B, SK6812, APA102, etc.)
 * @param driverType Explicit driver selection (default: AUTO)
 */
PhysicalStrip* NeoPixelManager::addSpiStrip(uint32_t mosiPin, uint32_t sckPin, uint16_t ledCount, LedProtocol protocol, DriverType driverType)
{
#if NEOPIXEL_ENFORCE_LIMITS
    // Check if maximum number of strips reached
    if (_strips.size() >= NEOPIXEL_MAX_PHYSICAL_STRIPS)
    {
        logDebugP("NeoPixelManager: Maximum physical strips limit reached (%d/%d)",
                  _strips.size(), NEOPIXEL_MAX_PHYSICAL_STRIPS);
        _errorCount++;
        return nullptr;
    }
#endif

    // Prüfe ob Ressourcen verfügbar sind
    if (!checkResourcesAvailable(protocol))
    {
        logDebugP("NeoPixelManager: No resources available for SPI protocol %d", (int)protocol);
        _errorCount++;
        return nullptr;
    }

    // Validierungen für SPI_PIO
    if (driverType == DriverType::SPI_PIO)
    {
#if !defined(ARDUINO_ARCH_RP2040) && !defined(PICO_RP2350)
        logDebugP("ERROR: SPI_PIO nur auf RP2040/RP2350 verfügbar!");
        _errorCount++;
        return nullptr;
#endif
    }

    // Erstelle neuen SPI-Strip mit expliziter Driver-Auswahl
    PhysicalStrip* strip = new PhysicalStrip(mosiPin, ledCount, protocol, sckPin, driverType);
    if (!strip)
    {
        logDebugP("NeoPixelManager: Konnte SPI-Strip nicht erstellen (MOSI=%d, SCK=%d, Driver=%d)",
                  mosiPin, sckPin, (int)driverType);
        _errorCount++;
        return nullptr;
    }

    _strips.push_back(strip);
    logDebugP("NeoPixelManager: Added SPI strip at MOSI=%d, SCK=%d with %d LEDs (Driver: %d)",
              mosiPin, sckPin, ledCount, (int)driverType);

    return strip;
}

/**
 * Add PhysicalStrip with ColorOrder
 */
PhysicalStrip* NeoPixelManager::addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol, ColorOrder colorOrder)
{
    PhysicalStrip* strip = addStrip(pin, ledCount, protocol);
    if (strip)
    {
        strip->setColorOrder(colorOrder);
        logDebugP("NeoPixelManager: Set ColorOrder %d for strip at pin %d", (int)colorOrder, pin);
    }
    return strip;
}

/**
 * Add PhysicalStrip with ColorOrder and DriverType
 */
PhysicalStrip* NeoPixelManager::addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol, DriverType driverType, ColorOrder colorOrder)
{
    PhysicalStrip* strip = addStrip(pin, ledCount, protocol, driverType);
    if (strip)
    {
        strip->setColorOrder(colorOrder);
        logDebugP("NeoPixelManager: Set ColorOrder %d for strip at pin %d", (int)colorOrder, pin);
    }
    return strip;
}

/**
 * Add PhysicalStrip with ColorOrder and TimingMode
 */
PhysicalStrip* NeoPixelManager::addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol, ColorOrder colorOrder, TimingMode timingMode)
{
#if NEOPIXEL_ENFORCE_LIMITS
    if (_strips.size() >= NEOPIXEL_MAX_PHYSICAL_STRIPS)
    {
        logDebugP("NeoPixelManager: Maximum physical strips limit reached (%d/%d)",
                  _strips.size(), NEOPIXEL_MAX_PHYSICAL_STRIPS);
        _errorCount++;
        return nullptr;
    }
#endif

    if (!checkResourcesAvailable(protocol))
    {
        logDebugP("NeoPixelManager: No resources available for protocol %d", (int)protocol);
        _errorCount++;
        return nullptr;
    }

    PhysicalStrip* strip = new PhysicalStrip(pin, ledCount, protocol, DriverType::AUTO, timingMode);
    if (!strip)
    {
        _errorCount++;
        return nullptr;
    }

    strip->setColorOrder(colorOrder);
    _strips.push_back(strip);
    logDebugP("NeoPixelManager: Added strip at pin %d with %d LEDs (ColorOrder: %d, TimingMode: %d)",
              pin, ledCount, (int)colorOrder, (int)timingMode);
    return strip;
}

/**
 * Add PhysicalStrip with ColorOrder, DriverType and TimingMode
 */
PhysicalStrip* NeoPixelManager::addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol, DriverType driverType, ColorOrder colorOrder, TimingMode timingMode)
{
#if NEOPIXEL_ENFORCE_LIMITS
    if (_strips.size() >= NEOPIXEL_MAX_PHYSICAL_STRIPS)
    {
        logDebugP("NeoPixelManager: Maximum physical strips limit reached (%d/%d)",
                  _strips.size(), NEOPIXEL_MAX_PHYSICAL_STRIPS);
        _errorCount++;
        return nullptr;
    }
#endif

    if (!checkResourcesAvailable(protocol))
    {
        logDebugP("NeoPixelManager: No resources available for protocol %d", (int)protocol);
        _errorCount++;
        return nullptr;
    }

    PhysicalStrip* strip = new PhysicalStrip(pin, ledCount, protocol, driverType, timingMode);
    if (!strip)
    {
        logDebugP("NeoPixelManager: Could not create strip (Pin %d, Driver %d)",
                  pin, (int)driverType);
        _errorCount++;
        return nullptr;
    }

    strip->setColorOrder(colorOrder);
    _strips.push_back(strip);
    _mappingDirty = true; // Mapping needs rebuild
    logDebugP("NeoPixelManager: Added strip at pin %d with %d LEDs (Driver: %d, ColorOrder: %d, TimingMode: %d)",
              pin, ledCount, (int)driverType, (int)colorOrder, (int)timingMode);
    return strip;
}

/**
 * Add SPI PhysicalStrip with ColorOrder
 */
PhysicalStrip* NeoPixelManager::addSpiStrip(uint32_t mosiPin, uint32_t sckPin, uint16_t ledCount, LedProtocol protocol, ColorOrder colorOrder)
{
    PhysicalStrip* strip = addSpiStrip(mosiPin, sckPin, ledCount, protocol);
    if (strip)
    {
        strip->setColorOrder(colorOrder);
        logDebugP("NeoPixelManager: Set ColorOrder %d for SPI strip at MOSI=%d", (int)colorOrder, mosiPin);
    }
    return strip;
}

/**
 * Add SPI PhysicalStrip with ColorOrder and DriverType
 */
PhysicalStrip* NeoPixelManager::addSpiStrip(uint32_t mosiPin, uint32_t sckPin, uint16_t ledCount, LedProtocol protocol, DriverType driverType, ColorOrder colorOrder)
{
    PhysicalStrip* strip = addSpiStrip(mosiPin, sckPin, ledCount, protocol, driverType);
    if (strip)
    {
        strip->setColorOrder(colorOrder);
        logDebugP("NeoPixelManager: Set ColorOrder %d for SPI strip at MOSI=%d", (int)colorOrder, mosiPin);
    }
    return strip;
}

/**
 * Add SPI PhysicalStrip with ColorOrder and custom frequency
 */
PhysicalStrip* NeoPixelManager::addSpiStrip(uint32_t mosiPin, uint32_t sckPin, uint16_t ledCount, LedProtocol protocol, ColorOrder colorOrder, uint32_t frequencyHz)
{
    PhysicalStrip* strip = new PhysicalStrip(mosiPin, ledCount, protocol, sckPin, -1, frequencyHz);
    if (!strip)
    {
        _errorCount++;
        return nullptr;
    }

    strip->setColorOrder(colorOrder);
    _strips.push_back(strip);
    logDebugP("NeoPixelManager: Added SPI strip at MOSI=%d, SCK=%d with %d LEDs, %d Hz",
              mosiPin, sckPin, ledCount, frequencyHz);
    return strip;
}

/**
 * @brief Remove a PhysicalStrip
 * @param strip Pointer to the PhysicalStrip to remove
 * @return true if the strip was found and removed
 * @return false if the strip was not found
 */
namespace
{
    /**
     * @brief Bytes per pixel of the buffer a strip actually owns
     *
     * Derived from the driver's own allocation, not from ColorOrder: the two disagree
     * whenever the configured order and the driver's protocol carry a different channel
     * count, and the buffer is what the reader indexes into.
     */
    inline uint8_t bufferStride(PhysicalStrip* strip)
    {
        if (!strip) return 3;
        // Same source the driver sizes its buffer from. Deriving it from the buffer length
        // breaks as soon as the frame carries a prefix, as TM1814 does with C1 and C2.
        const uint8_t stride = ProtocolHelper::getBytesPerLed(strip->getProtocol());
        return (stride >= 2 && stride <= 10) ? stride : 3;
    }

    uint32_t measurePhysicalCurrent(const PowerManager& power, PhysicalStrip* strip)
    {
        if (!strip) return 0;
        if (strip->isSpiStrip())
        {
            // SPI frames carry start frames, brightness bytes or packed channels; the driver decodes them
            const IHardwareDriver* driver = strip->getDriver();
            return driver ? power.calculateDriverCurrent(*driver, strip->getLedCount(), strip->getProtocol()) : 0;
        }
        const uint8_t* buffer = strip->getBuffer();
        if (!buffer) return 0;
        return power.calculateStripCurrent(buffer, strip->getLedCount(), strip->getProtocol(), strip->getColorOrder());
    }

    /** @brief Current of the strip with every channel at full level, measured as measurePhysicalCurrent(). */
    uint32_t maxPhysicalCurrent(const PowerManager& power, PhysicalStrip* strip)
    {
        if (!strip) return 0;
        if (strip->isSpiStrip()) return power.maxDriverCurrent(strip->getLedCount(), strip->getProtocol());
        return power.maxStripCurrent(strip->getLedCount(), strip->getProtocol(), strip->getColorOrder());
    }
} // namespace

NeoPixelManager::StripPowerStats NeoPixelManager::makeStripStats(PhysicalStrip* strip, uint32_t currentMa, uint32_t limitMa,
                                                                 uint32_t ownLimitMa) const
{
    StripPowerStats stats;
    stats.currentMa = currentMa;
    stats.limitMa = limitMa;
    stats.referenceMa = ownLimitMa ? ownLimitMa : maxPhysicalCurrent(_powerManager, strip);
    stats.loadPercent = loadPercentOf(currentMa, stats.referenceMa);
    return stats;
}

uint32_t NeoPixelManager::measureStripCurrent(PhysicalStrip* strip) const
{
    return measurePhysicalCurrent(_powerManager, strip);
}

uint32_t NeoPixelManager::measureStripMaxCurrent(PhysicalStrip* strip) const
{
    return maxPhysicalCurrent(_powerManager, strip);
}

bool NeoPixelManager::removeStrip(PhysicalStrip* strip)
{
    if (!strip) return false;

    // The frame state caches raw strip pointers; drop the frame before anything is freed.
    if (_framePhase != FramePhase::Idle) flushFrame();
    _framePhase = FramePhase::Idle;
    _startedStrips.clear();
    _exclusiveActive = nullptr;
    _exclusiveIndex = 0;

    for (auto it = _strips.begin(); it != _strips.end(); ++it)
    {
        if (*it == strip)
        {
            // Detach from every consumer BEFORE freeing, or their cached raw pointers
            // dangle and the next show()/syncToPhysical()/power-stat read dereferences
            // freed heap (silent reboot on RP2350).
            for (VirtualStrip* vs : _virtualStrips)
                if (vs) vs->detachPhysicalStrip(strip);
            _stripPowerCache.erase(strip);
            _stripAblSlew.erase(strip);
            _physToVirtualMap.erase(strip);
            _mappingDirty = true; // force phys→virtual map rebuild on next sync

            delete *it;
            _strips.erase(it);
            return true;
        }
    }

    return false;
}

/**
 * @brief Get a PhysicalStrip by index
 * @param index Index of the strip
 * @return PhysicalStrip* Pointer to the PhysicalStrip, or nullptr if index is out of range
 */
PhysicalStrip* NeoPixelManager::getStrip(uint32_t index)
{
    if (index >= _strips.size()) return nullptr;
    return _strips[index];
}

/**
 * @brief Find a PhysicalStrip by its data pin
 * @param pin GPIO pin number
 * @return PhysicalStrip* Pointer to the PhysicalStrip, or nullptr if not found
 */
PhysicalStrip* NeoPixelManager::findStripByPin(uint32_t pin)
{
    for (auto strip : _strips)
    {
        if (strip && strip->getDataPin() == pin)
        {
            return strip;
        }
    }
    return nullptr;
}

// =====================================================================
// Initialization & Control
// =====================================================================
/**
 * Initialisiere alle Strips
 * @return true wenn alle erfolgreich initialisiert
 */
bool NeoPixelManager::init()
{
    // REMOVED: if (_initialized) return true;
    // Allow re-initialization when strips are added dynamically!

    // logDebugP("NeoPixelManager: Initializing %d strips...", _strips.size());
    logDebugP("Initializing NeoPixelManager with %d strips", _strips.size());

    int successCount = 0;
    for (auto strip : _strips)
    {
        if (strip)
        {
            // Re-init is safe, strips check if already initialized
            if (strip->init())
            {
                successCount++;
            }
            else
            {
                logDebugP("NeoPixelManager: Failed to init strip at pin %d", strip->getDataPin());
                _errorCount++;
            }
        }
    }

    if (successCount == (int)_strips.size())
    {
        _initialized = true;
        logDebugP("NeoPixelManager: All strips initialized successfully");
        return true;
    }

    // Run with whatever came up. Treating one failed strip as a total failure left every
    // other strip dark and stopped effect rendering for the whole device.
    _initialized = (successCount > 0);
    if (successCount > 0)
        logErrorP("NeoPixelManager: only %d/%d strips initialized, continuing with those",
                  successCount, (int)_strips.size());
    else
        logErrorP("NeoPixelManager: no strip could be initialized");
    return false;
}

/**
 * Reset all strips
 */
void NeoPixelManager::reset()
{
    for (auto strip : _strips)
    {
        if (strip)
        {
            strip->clear();
        }
    }
    _errorCount = 0;
    _updateCount = 0;
}

/**
 * Apply global power limiting to all PhysicalStrip buffers
 * Phase 3: Must be called AFTER syncAll() (works on PhysicalStrip buffers)
 * @public
 */
/**
 * @brief Sum the current across all strips without changing a single pixel
 *
 * Used while global limiting is switched off, so the console keeps a live total
 * without paying for it on every frame.
 */
void NeoPixelManager::measureCurrentOnly()
{
    uint32_t total = 0;
    for (auto phys : _strips)
    {
        if (!phys) continue;
        total += measurePhysicalCurrent(_powerManager, phys);
    }

    const uint32_t limit = _powerManager.getMaxCurrent();
    _powerManager.setCachedCurrentValues(total, total);
    _globalCurrentMa = total;
    _globalLimitMa = limit;
    _globalLoadPercent = loadPercentOf(total, limit);
}

/**
 * @brief Limit the strips with their own limit ("Fester Wert" / "Pro LED") and cache their stats.
 * @return true if at least one strip was dimmed
 */
bool NeoPixelManager::applyOwnStripLimits()
{
    bool applied = false;
    for (auto phys : _strips)
    {
        if (!phys) continue;

        auto* cfg = phys->getConfig();
        if (!cfg) continue;

        uint8_t stripPowerMode = cfg->getPowerLimitMode();

        // Only process strips with individual limits
        if (stripPowerMode == 0 || stripPowerMode == 1) continue;

        uint32_t stripLimit = 0;

        if (stripPowerMode == 2)
        {
            stripLimit = cfg->getMaxCurrentMa();
        }
        else if (stripPowerMode == 3)
        {
            // PerLED: Use physical LED count (not VirtualStrip sum)
            stripLimit = phys->getLedCount() * cfg->getCurrentPerLedMa();
        }

        // Calculate current from PhysicalStrip buffer
        if (!phys->getBuffer()) continue;
        const uint32_t stripRequestedCurrent = measurePhysicalCurrent(_powerManager, phys);

        if (stripLimit == 0)
        {
            // Own limit of 0 mA: nothing to limit, the current is still reported
            _stripPowerCache[phys] = makeStripStats(phys, stripRequestedCurrent, 0, 0);
            continue;
        }

        // Get ABL parameters
        uint8_t autoBrLimit = cfg->getAutoBrightnessLimit();
        uint8_t threshold = cfg->getPowerLimitThreshold();

        // Apply ABL if needed
        uint32_t actualCurrent = stripRequestedCurrent;
        const float stripScale = slewStripScale(phys, ablScale(stripRequestedCurrent, stripLimit, threshold, autoBrLimit),
                                                cfg->getAblSlewRate());
        // A dark strip during the slew recovery has nothing to dim and must not report limiting (as the GLOBAL budget)
        if (stripScale < 1.0f && stripRequestedCurrent > 0)
        {
            if (applyScaleToPhysicalBuffer(phys, stripScale))
            {
                actualCurrent = scaledCurrentMa(stripRequestedCurrent, stripScale, stripLimit);
                applied = true;
            }
        }

        // Update cache
        _stripPowerCache[phys] = makeStripStats(phys, actualCurrent, stripLimit, stripLimit);
    }
    return applied;
}

/**
 * @brief Apply the ABL slew rate to the GLOBAL budget scale.
 * @note A lower scale applies at once so the supply never sees the overload; a higher one rises by
 *       the slew rate in percent per second (0 or 100 = at once).
 */
float NeoPixelManager::slewGlobalScale(float target)
{
    const uint32_t now = millis();
    const uint32_t dt = now - _globalAblMs;
    _globalAblMs = now;

    const uint8_t rate = _powerManager.getBrightnessSlewRate();
    if (target <= _globalAblScale || rate == 0 || rate >= 100)
    {
        _globalAblScale = target;
        return target;
    }
    const float step = (float)rate * (float)dt / 100000.0f;
    _globalAblScale = (target - _globalAblScale > step) ? _globalAblScale + step : target;
    return _globalAblScale;
}

/**
 * @brief Apply an ABL slew rate to the scale of one strip limited on its own.
 * @note Same rule as slewGlobalScale(): a lower scale applies at once, a higher one rises by the rate in
 *       percent per second (0 or 100 = at once).
 */
float NeoPixelManager::slewStripScale(PhysicalStrip* phys, float target, uint8_t rate)
{
    StripAblSlew& slew = _stripAblSlew[phys];
    const uint32_t now = millis();
    const uint32_t dt = now - slew.ms;
    slew.ms = now;

    if (target <= slew.scale || rate == 0 || rate >= 100)
    {
        slew.scale = target;
        return target;
    }
    const float step = (float)rate * (float)dt / 100000.0f;
    slew.scale = (target - slew.scale > step) ? slew.scale + step : target;
    return slew.scale;
}

void NeoPixelManager::applyPowerLimit()
{
    if (_framePhase != FramePhase::Idle) return; // scales the buffers raw, public API

    // Rebuild mapping if needed (for LED count calculations)
    if (_mappingDirty)
    {
        rebuildPhysToVirtualMapping();
    }
    bool limitApplied = false; // published once at the end, read by the module between frames

    // Global limiting switched off in ETS: only strips with their own limit are limited (every
    // frame). The total is measured once per second for the console - walking every pixel of
    // every strip once per frame for that only costs frame rate, and a lower frame rate shows up
    // directly in millis()-driven effects.
    if (!_powerManager.isEnabled())
    {
        _stripPowerCache.clear(); // only strips with their own limit are measured here
        const bool applied = applyOwnStripLimits();
        const uint32_t now = millis();
        if ((uint32_t)(now - _lastIdleCurrentMeasureMs) >= kIdleCurrentMeasureIntervalMs)
        {
            _lastIdleCurrentMeasureMs = now;
            measureCurrentOnly();
        }
        _powerLimitActive = applied;
        if (applied) _powerLimitSeen = true;
        return;
    }

    PowerLimitMode mode = _powerManager.getPowerLimitMode();

    if (mode == PowerLimitMode::GLOBAL)
    {
        // GLOBAL MODE: All strips using global power limit share one budget
        // Calculate total requested current from ALL "UseGlobal" strips

        uint32_t totalRequestedCurrent = 0;
        uint32_t unscalableCurrent = 0; // SPI strips: applyScaleToPhysicalBuffer() leaves them unchanged

        // Step 1: Sum up requested current from all PhysicalStrips with "UseGlobal" mode
        for (auto phys : _strips)
        {
            if (!phys) continue;

            auto* cfg = phys->getConfig();
            if (!cfg) continue;

            uint8_t stripPowerMode = cfg->getPowerLimitMode();
            if (stripPowerMode != 1)
            {
                continue; // Skip if not using global
            }

            // Calculate current from PhysicalStrip buffer (after syncAll())
            const uint32_t stripCurrent = measurePhysicalCurrent(_powerManager, phys);
            totalRequestedCurrent += stripCurrent;
            if (phys->isSpiStrip()) unscalableCurrent += stripCurrent;
        }

        // Step 2: One scale for the shared budget, same curve as a strip with its own limit
        uint32_t effectiveLimit = _powerManager.getMaxCurrent();
        const float globalScale = slewGlobalScale(ablScale(totalRequestedCurrent, effectiveLimit,
                                                           _powerManager.getThresholdPercent(),
                                                           _powerManager.getMaxBrightnessPercent()));

        if (globalScale < 1.0f)
        {
            const uint32_t scalableCurrent = totalRequestedCurrent - unscalableCurrent;
            const uint32_t actualCurrent = unscalableCurrent + scaledCurrentMa(scalableCurrent, globalScale, 0);
            // Only content that is dimmed counts (no SPI strip, not all dark during the slew recovery)
            if (scalableCurrent > 0) limitApplied = true;

            // Step 3: Apply same scale to ALL PhysicalStrip buffers with UseGlobal mode
            for (auto phys : _strips)
            {
                if (!phys) continue;
                auto* cfg = phys->getConfig();
                if (!cfg) continue;

                uint8_t stripPowerMode = cfg->getPowerLimitMode();
                if (stripPowerMode == 1 && phys->getBuffer())
                {
                    (void)applyScaleToPhysicalBuffer(phys, globalScale);
                }
            }

            _powerManager.setCachedCurrentValues(totalRequestedCurrent, actualCurrent);

            // Cache global stats
            _globalCurrentMa = actualCurrent;
            _globalLimitMa = effectiveLimit;
            _globalLoadPercent = loadPercentOf(actualCurrent, effectiveLimit);
        }
        else
        {
            // No limiting needed
            _powerManager.setCachedCurrentValues(totalRequestedCurrent, totalRequestedCurrent);

            _globalCurrentMa = totalRequestedCurrent;
            _globalLimitMa = effectiveLimit;
            _globalLoadPercent = loadPercentOf(totalRequestedCurrent, effectiveLimit);
        }

        // Cache per-strip stats for ALL strips (for monitoring)
        _stripPowerCache.clear();

        for (auto phys : _strips)
        {
            if (!phys) continue;
            auto* cfg = phys->getConfig();
            if (!cfg) continue;

            uint8_t stripPowerMode = cfg->getPowerLimitMode();

            // Calculate current from PhysicalStrip buffer
            const uint32_t stripCurrent = measurePhysicalCurrent(_powerManager, phys);

            // Determine effective limit based on mode
            uint32_t stripLimit = 0;

            if (stripPowerMode == 0)
            {
                stripLimit = 0; // Disabled
            }
            else if (stripPowerMode == 1)
            {
                stripLimit = effectiveLimit; // UseGlobal
            }
            else if (stripPowerMode == 2)
            {
                stripLimit = cfg->getMaxCurrentMa(); // FixedValue
            }
            else if (stripPowerMode == 3)
            {
                // PerLED: Use physical LED count (not VirtualStrip sum)
                stripLimit = phys->getLedCount() * cfg->getCurrentPerLedMa();
            }

            // "Global verwenden" shares the device budget: its load refers to the strip's own maximum
            const uint32_t ownLimit = (stripPowerMode == 1) ? 0 : stripLimit;
            _stripPowerCache[phys] = makeStripStats(phys, stripCurrent, stripLimit, ownLimit);
        }

        // Strips with their own limit are limited even in GLOBAL mode
        if (applyOwnStripLimits()) limitApplied = true;
    }
    else if (mode == PowerLimitMode::PER_CHANNEL)
    {
        // PER_CHANNEL MODE: Each PhysicalStrip gets its own limit

        _stripPowerCache.clear();

        // FIRST PASS: Calculate and cache current consumption for ALL strips
        for (auto phys : _strips)
        {
            if (!phys) continue;
            auto* cfg = phys->getConfig();
            if (!cfg) continue;

            uint8_t stripPowerMode = cfg->getPowerLimitMode();

            // Calculate current from PhysicalStrip buffer
            const uint32_t stripRequestedCurrent = measurePhysicalCurrent(_powerManager, phys);

            // Determine strip limit
            uint32_t stripLimit = 0;

            if (stripPowerMode == 0)
            {
                stripLimit = 0; // Disabled
            }
            else if (stripPowerMode == 1)
            {
                stripLimit = _powerManager.getMaxCurrent(); // Use global
            }
            else if (stripPowerMode == 2)
            {
                stripLimit = cfg->getMaxCurrentMa(); // Fixed
            }
            else if (stripPowerMode == 3)
            {
                // PerLED: Use physical LED count (not VirtualStrip sum)
                stripLimit = phys->getLedCount() * cfg->getCurrentPerLedMa();
            }

            // Cache stats
            _stripPowerCache[phys] = makeStripStats(phys, stripRequestedCurrent, stripLimit, stripLimit);
        }

        // SECOND PASS: Apply power limiting to active strips
        for (auto phys : _strips)
        {
            if (!phys) continue;

            auto* cfg = phys->getConfig();
            if (!cfg) continue;

            uint8_t stripPowerMode = cfg->getPowerLimitMode();

            // 0=Disabled - skip limiting (already cached above)
            if (stripPowerMode == 0) continue;

            // Get cached values
            auto cacheIt = _stripPowerCache.find(phys);
            if (cacheIt == _stripPowerCache.end()) continue;

            uint32_t stripRequestedCurrent = cacheIt->second.currentMa;
            uint32_t stripLimit = cacheIt->second.limitMa;

            if (stripLimit == 0) continue; // No limit set

            // Get ABL parameters for this strip
            uint8_t autoBrLimit = 100;
            uint8_t threshold = 80;

            if (stripPowerMode == 1)
            {
                // Use global ABL settings
                autoBrLimit = _powerManager.getMaxBrightnessPercent();
                threshold = _powerManager.getThresholdPercent();
            }
            else if (stripPowerMode > 1)
            {
                // Use per-strip ABL settings
                autoBrLimit = cfg->getAutoBrightnessLimit();
                threshold = cfg->getPowerLimitThreshold();
            }

            // Apply ABL-based limiting if needed
            uint32_t actualCurrent = stripRequestedCurrent;
            // "Global verwenden" follows the global slew rate, an own limit the strip's
            const uint8_t slewRate = (stripPowerMode == 1) ? _powerManager.getBrightnessSlewRate() : cfg->getAblSlewRate();
            const float stripScale = slewStripScale(phys, ablScale(stripRequestedCurrent, stripLimit, threshold, autoBrLimit), slewRate);
            // A dark strip during the slew recovery has nothing to dim and must not report limiting (as the GLOBAL budget)
            if (stripScale < 1.0f && stripRequestedCurrent > 0)
            {
                if (applyScaleToPhysicalBuffer(phys, stripScale))
                {
                    actualCurrent = scaledCurrentMa(stripRequestedCurrent, stripScale, stripLimit);
                    limitApplied = true;
                }

                cacheIt->second.currentMa = actualCurrent;
                cacheIt->second.loadPercent = loadPercentOf(actualCurrent, cacheIt->second.referenceMa);
            }
        }

        // Calculate global totals
        _globalCurrentMa = 0;
        _globalLimitMa = 0;
        for (const auto& entry : _stripPowerCache)
        {
            _globalCurrentMa += entry.second.currentMa;
            _globalLimitMa += entry.second.limitMa;
        }
        _globalLoadPercent = loadPercentOf(_globalCurrentMa, _globalLimitMa);
    }
    else if (mode == PowerLimitMode::PER_LED)
    {
        // PER_LED MODE: Limit calculated from LED count * mA per LED

        uint8_t globalCurrentPerLed = _powerManager.getMaxCurrentPerLed();

        _stripPowerCache.clear();

        // FIRST PASS: Calculate and cache current consumption
        for (auto phys : _strips)
        {
            if (!phys) continue;
            auto* cfg = phys->getConfig();
            if (!cfg) continue;

            uint8_t stripPowerMode = cfg->getPowerLimitMode();

            // Calculate current from PhysicalStrip buffer
            const uint32_t stripRequestedCurrent = measurePhysicalCurrent(_powerManager, phys);

            // Determine strip limit
            uint32_t stripLimit = 0;

            if (stripPowerMode == 0)
            {
                stripLimit = 0; // Disabled
            }
            else if (stripPowerMode == 1)
            {
                // UseGlobal: Use physical LED count (not VirtualStrip sum)
                stripLimit = phys->getLedCount() * globalCurrentPerLed;
            }
            else if (stripPowerMode == 2)
            {
                stripLimit = cfg->getMaxCurrentMa(); // Fixed
            }
            else if (stripPowerMode == 3)
            {
                // PerLED: Use physical LED count (not VirtualStrip sum)
                stripLimit = phys->getLedCount() * cfg->getCurrentPerLedMa();
            }

            // Cache stats
            _stripPowerCache[phys] = makeStripStats(phys, stripRequestedCurrent, stripLimit, stripLimit);
        }

        // SECOND PASS: Apply power limiting
        for (auto phys : _strips)
        {
            if (!phys) continue;
            auto* cfg = phys->getConfig();
            if (!cfg) continue;

            uint8_t stripPowerMode = cfg->getPowerLimitMode();
            if (stripPowerMode == 0) continue; // Skip disabled

            auto cacheIt = _stripPowerCache.find(phys);
            if (cacheIt == _stripPowerCache.end()) continue;

            uint32_t stripRequestedCurrent = cacheIt->second.currentMa;
            uint32_t stripLimit = cacheIt->second.limitMa;

            if (stripLimit == 0) continue;

            // Get ABL parameters
            uint8_t autoBrLimit = 100;
            uint8_t threshold = 80;

            if (stripPowerMode == 1)
            {
                autoBrLimit = _powerManager.getMaxBrightnessPercent();
                threshold = _powerManager.getThresholdPercent();
            }
            else if (stripPowerMode > 1)
            {
                autoBrLimit = cfg->getAutoBrightnessLimit();
                threshold = cfg->getPowerLimitThreshold();
            }

            // Apply ABL if needed
            uint32_t actualCurrent = stripRequestedCurrent;
            // "Global verwenden" follows the global slew rate, an own limit the strip's
            const uint8_t slewRate = (stripPowerMode == 1) ? _powerManager.getBrightnessSlewRate() : cfg->getAblSlewRate();
            const float stripScale = slewStripScale(phys, ablScale(stripRequestedCurrent, stripLimit, threshold, autoBrLimit), slewRate);
            // A dark strip during the slew recovery has nothing to dim and must not report limiting (as the GLOBAL budget)
            if (stripScale < 1.0f && stripRequestedCurrent > 0)
            {
                if (applyScaleToPhysicalBuffer(phys, stripScale))
                {
                    actualCurrent = scaledCurrentMa(stripRequestedCurrent, stripScale, stripLimit);
                    limitApplied = true;
                }

                cacheIt->second.currentMa = actualCurrent;
                cacheIt->second.loadPercent = loadPercentOf(actualCurrent, cacheIt->second.referenceMa);
            }
        }

        // Calculate global totals
        _globalCurrentMa = 0;
        _globalLimitMa = 0;
        for (const auto& entry : _stripPowerCache)
        {
            _globalCurrentMa += entry.second.currentMa;
            _globalLimitMa += entry.second.limitMa;
        }
        _globalLoadPercent = loadPercentOf(_globalCurrentMa, _globalLimitMa);
    }
    _powerLimitActive = limitApplied;
    if (limitApplied) _powerLimitSeen = true;
}

/**
 * Helper: Apply brightness scale to VirtualStrip buffer
 * @private
 */
void NeoPixelManager::applyScaleToBuffer(VirtualStrip* vstrip, float scale)
{
    if (!vstrip || !vstrip->getBuffer()) return;

    uint16_t ledCount = vstrip->getLedCount();
    uint8_t bytesPerPixel = vstrip->getBytesPerLed();
    uint8_t* buffer = vstrip->getBuffer();

    // Scale all pixels in this VirtualStrip
    for (uint16_t i = 0; i < ledCount; i++)
    {
        // Use size_t for offset calculation to prevent arithmetic overflow
        // (i * bytesPerPixel can exceed uint16_t range for large LED counts)
        size_t offset = (size_t)i * bytesPerPixel;

        // Validate buffer bounds before access
        size_t bufferSize = vstrip->getBufferSize();
        if (offset + bytesPerPixel > bufferSize)
        {
            logErrorP("NeoPixelManager: Power limiting buffer overflow! LED %u, offset %u, bufferSize %u",
                      i, (uint32_t)offset, (uint32_t)bufferSize);
            break; // Skip remaining LEDs for this strip
        }

        buffer[offset] = (uint8_t)(buffer[offset] * scale);         // R
        buffer[offset + 1] = (uint8_t)(buffer[offset + 1] * scale); // G
        buffer[offset + 2] = (uint8_t)(buffer[offset + 2] * scale); // B
        if (bytesPerPixel >= 4)
        {
            buffer[offset + 3] = (uint8_t)(buffer[offset + 3] * scale); // W
        }
        if (bytesPerPixel >= 5)
        {
            buffer[offset + 4] = (uint8_t)(buffer[offset + 4] * scale); // CW
        }
    }
}

/**
 * Helper: Apply brightness scale to PhysicalStrip buffer
 * Used by applyPowerLimit() when working on PhysicalStrip buffers (after syncAll())
 * @private
 */
bool NeoPixelManager::applyScaleToPhysicalBuffer(PhysicalStrip* phys, float scale)
{
    if (!phys || !phys->getBuffer()) return false;

    // SPI (APA102/SK9822) buffers are FRAMED (start/end frame + per-LED 111-marker brightness byte),
    // not contiguous RGB — scaling them as RGB corrupts the frame markers. Skip ABL for SPI here
    // (proper APA102 dimming via the 5-bit global-brightness field is a separate task).
    if (phys && phys->isSpiStrip())
        return false;

    uint16_t ledCount = phys->getLedCount();
    uint8_t bytesPerPixel = bufferStride(phys);
    uint8_t* buffer = phys->getBuffer();
    size_t bufferSize = phys->getBufferSize();

    const uint8_t prefix = ProtocolHelper::getSerialPrefixBytes(phys->getProtocol());
    const size_t limit = (size_t)prefix + (size_t)ledCount * bytesPerPixel;
    if (limit > bufferSize)
    {
        logErrorP("NeoPixelManager: Power limiting needs %u bytes, strip buffer has %u",
                  (unsigned)limit, (unsigned)bufferSize);
        return false;
    }
    for (size_t i = prefix; i < limit; ++i)
        buffer[i] = (uint8_t)(buffer[i] * scale);
    return true;
}

/**
 * @brief Rebuild Physical→Virtual mapping table (performance optimization)
 *
 * Pre-computes which VirtualStrips use which PhysicalStrips to avoid O(n²) nested loops
 * in power limiting. Called automatically when mapping becomes dirty (after addStrip/addVirtualStrip).
 * @private
 */
void NeoPixelManager::rebuildPhysToVirtualMapping()
{
    _physToVirtualMap.clear();

    // Build mapping: PhysicalStrip → [VirtualStrip1, VirtualStrip2, ...]
    for (auto vstrip : _virtualStrips)
    {
        if (!vstrip) continue;

        // Check all physical strips attached to this virtual strip
        for (uint16_t i = 0; i < vstrip->getPhysicalStripCount(); i++)
        {
            PhysicalStrip* phys = vstrip->getPhysicalStrip(i);
            if (phys)
            {
                _physToVirtualMap[phys].push_back(vstrip);
            }
        }
    }

    _mappingDirty = false;
    logDebugP("NeoPixelManager: Rebuilt Phys→Virtual mapping (%u physical, %u virtual strips)",
              _physToVirtualMap.size(), _virtualStrips.size());
}

/**
 * Sync all VirtualStrips to their PhysicalStrips
 * Handles hardware brightness and dirty flag checking
 * Call this BEFORE applyPowerLimit() and before showAll()
 */
bool NeoPixelManager::syncAll()
{
    if (!_initialized) return false;

    bool allSuccess = true;

    // Rebuild every physical buffer from its logical virtual source before
    // power limiting. ABL scales physical bytes in place, so synchronizing only
    // dirty virtual strips would compound the previous frame's scale. The
    // physical-frame snapshot in showAll() filters unchanged wire transfers.
    for (auto vstrip : _virtualStrips)
    {
        if (vstrip)
        {
            // Hardware brightness is now managed via PhysicalStripConfig
            // Use 'neo phys config <id> brightness <16-30>' to change it for SPI strips
            if (!vstrip->syncToPhysical()) allSuccess = false;
        }
    }

    return allSuccess;
}

/**
 * @brief Advance the hardware transfer by one step (non-blocking)
 * @return false once anything in the running frame failed
 *
 * A frame spans several loop passes instead of blocking one for its whole duration.
 */
bool NeoPixelManager::showAll()
{
    if (!_initialized)
    {
        _errorCount++;
        return false;
    }

    switch (_framePhase)
    {
        case FramePhase::Idle:
            return beginFrame();
        case FramePhase::Parallel:
            return advanceParallel();
        case FramePhase::Exclusive:
            return advanceExclusive();
    }

    return false;
}

/**
 * @brief Start every strip without a shared-transport restriction, concurrently
 */
bool NeoPixelManager::beginFrame()
{
    _frameStartMs = millis();
    _frameSuccess = true;
    _startedStrips.clear();
    _startedStrips.reserve(_strips.size());
    _exclusiveIndex = 0;
    _exclusiveActive = nullptr;

    uint32_t deadline = 0;

    for (auto strip : _strips)
    {
        // Skip strips that never came up: init() now keeps the device running on a partial
        // set, so an uninitialized strip here is expected, not an error to count.
        if (!strip || !strip->isInitialized()) continue;
        if (strip->getTransportArbitration() == PhysicalTransportArbitration::TXS0108E_EXCLUSIVE) continue;
        if (_suppressUnchangedFrames && !strip->isDirty()) continue;

        if (!strip->show())
        {
            _frameSuccess = false;
            _errorCount++;
            continue;
        }

        _startedStrips.push_back(strip);
        // Frame-derived deadline: a fixed cap rejects valid long strips.
        const uint32_t stripDeadline = strip->getTransferTimeoutMs();
        if (stripDeadline > deadline) deadline = stripDeadline;
    }

    _phaseDeadlineMs = millis() + deadline;
    _framePhase = FramePhase::Parallel;

    // Poll once: a frame without parallel strips, and a synchronous driver that is already
    // done, must not cost an extra render tick before the frame can advance.
    return advanceParallel();
}

/**
 * @brief Poll the parallel strips, then hand over to the exclusive phase
 */
bool NeoPixelManager::advanceParallel()
{
    for (auto strip : _startedStrips)
    {
        if (!strip->isBusy()) continue;

        if ((int32_t)(millis() - _phaseDeadlineMs) < 0) return _frameSuccess;

        // Past its deadline and still transmitting: an exclusive frame must not join it on the
        // wire. Abandon; the exclusive strips stay dirty and the next frame retries them.
        _frameSuccess = false;
        _errorCount++;
        finishFrame();
        return false;
    }

    for (auto strip : _startedStrips)
        if (!strip->isBusy()) strip->markFrameSent();

    _startedStrips.clear();
    _framePhase = FramePhase::Exclusive;

    return advanceExclusive();
}

/**
 * @brief Run the TXS0108E-exclusive strips one at a time
 *
 * Such a frame owns the shared translator from its reset interval through its final latch, so
 * it starts only once every other transfer has finished.
 */
bool NeoPixelManager::advanceExclusive()
{
    if (_exclusiveActive)
    {
        if (_exclusiveActive->isBusy())
        {
            if ((int32_t)(millis() - _phaseDeadlineMs) < 0) return _frameSuccess;

            // Starting the next one now would put two frames on the translator at once.
            _frameSuccess = false;
            _errorCount++;
            finishFrame();
            return false;
        }

        _exclusiveActive->markFrameSent();
        _exclusiveActive = nullptr;
    }

    while (_exclusiveIndex < _strips.size())
    {
        PhysicalStrip *strip = _strips[_exclusiveIndex];
        _exclusiveIndex++;

        if (!strip || !strip->isInitialized()) continue;
        if (strip->getTransportArbitration() != PhysicalTransportArbitration::TXS0108E_EXCLUSIVE) continue;
        if (_suppressUnchangedFrames && !strip->isDirty()) continue;

        if (!strip->show())
        {
            _frameSuccess = false;
            _errorCount++;
            continue;
        }

        _exclusiveActive = strip;
        _phaseDeadlineMs = millis() + strip->getTransferTimeoutMs();
        return _frameSuccess;
    }

    finishFrame();
    return _frameSuccess;
}

void NeoPixelManager::finishFrame()
{
    _framePhase = FramePhase::Idle;
    _startedStrips.clear();
    _exclusiveActive = nullptr;
    _exclusiveIndex = 0;
    _lastUpdateTime = millis() - _frameStartMs;
    if (_frameSuccess) _updateCount++;
}

/**
 * @brief Drive the in-flight frame to completion, blocking
 *
 * The render path must not use this - it reintroduces exactly the stall the state machine
 * exists to avoid. Bounded so a wedged strip cannot hang the caller.
 */
bool NeoPixelManager::flushFrame(uint32_t timeoutMs /* = 0 */)
{
    if (_framePhase == FramePhase::Idle) return true;

    if (timeoutMs == 0)
    {
        // Every remaining strip may still need a full frame, plus a margin for the latch.
        uint32_t budget = 0;
        for (auto strip : _strips)
            if (strip && strip->isInitialized()) budget += strip->getTransferTimeoutMs();
        timeoutMs = budget + 50;
    }

    const uint32_t start = millis();
    while (_framePhase != FramePhase::Idle)
    {
        showAll();
        if (_framePhase == FramePhase::Idle) break;

        if ((uint32_t)(millis() - start) >= timeoutMs)
        {
            logErrorP("flushFrame timeout - frame abandoned");
            _framePhase = FramePhase::Idle;
            _startedStrips.clear();
            _exclusiveActive = nullptr;
            _exclusiveIndex = 0;
            _errorCount++;
            return false;
        }

        delayMicroseconds(10);
    }

    return _frameSuccess;
}

/**
 * Convenience method: PowerLimit + Sync + Show all strips
 * @return "started, nothing has failed yet" - NOT "on the LEDs". Use flushFrame() for that.
 */
bool NeoPixelManager::updateAll()
{
    // Keep syncAll() off a live frame: on ESP32 the RMT encoder streams from the working
    // buffer and its setPixel() has no busy guard. Falling through once the wire is free
    // rather than returning keeps one render tick = one frame.
    if (_framePhase != FramePhase::Idle)
    {
        showAll();
        if (_framePhase != FramePhase::Idle)
        {
            _staleUpdateCount++;
            return _frameSuccess;
        }
    }

    // Never transmit a partially synchronized physical frame. A failed virtual
    // write remains dirty and will be retried in full on the next update.
    if (!syncAll())
    {
        _errorCount++;
        return false;
    }
    applyPowerLimit(); // Phase 3: ABL on PhysicalStrip buffers
    return showAll();  // Phase 4: PhysicalStrip → Hardware
}

/**
 * Update effects only (Phase 1)
 * Calculates new pixel values without touching hardware
 * @param deltaTime Time since last update in milliseconds
 */
void NeoPixelManager::updateEffects(uint32_t deltaTime)
{
    if (!_initialized) return;

    // Update all segment effects
    for (auto segment : _segments)
    {
        if (segment)
        {
            segment->update(deltaTime);
        }
    }
}

/**
 * Update all strips (non-blocking)
 * Full pipeline: Phase 1-4
 * @param deltaTime Time since last update in milliseconds
 */
/**
 * @brief Re-send the frame on strips configured for it while output is switched off
 *
 * Called instead of the normal pipeline when global power is off, where update() never
 * runs and the data line would stay silent indefinitely. Each strip decides for itself;
 * the buffers are already dark, so this only re-transmits them.
 */
void NeoPixelManager::loopOffRefresh()
{
    if (!_initialized) return;

    // The only path still running once the render tick stops (global power off), so it carries
    // the frame machine and keeps the direct show() below off a busy wire.
    if (_framePhase != FramePhase::Idle)
    {
        showAll();
        return;
    }

    const uint32_t now = millis();
    for (auto strip : _strips)
    {
        if (!strip || !strip->isInitialized()) continue;

        auto* cfg = strip->getConfig();
        if (!cfg || !cfg->getOffRefresh()) continue;

        // Unsigned subtraction stays correct across the millis() wrap.
        if ((uint32_t)(now - strip->getLastShowMs()) < kOffRefreshIntervalMs) continue;

        strip->show();
    }
}

void NeoPixelManager::update(uint32_t deltaTime)
{
    if (!_initialized)
    {
        _errorCount++;
        return;
    }

    // ========== PHASE 1: UPDATE EFFECTS ==========
    updateEffects(deltaTime);

    // ========== PHASE 2-4: POWER + SYNC + HARDWARE ==========
    updateAll(); // Calls: applyPowerLimit() → syncAll() → showAll()

    _lastUpdateTime = 0; // Override timing for non-blocking mode
}

/**
 * Check if any strip is busy
 * @return true if any strip is busy, false otherwise
 */
bool NeoPixelManager::isAnyBusy() const
{
    for (const auto strip : _strips)
    {
        if (strip && strip->isBusy())
        {
            return true;
        }
    }
    return false;
}

/**
 * Check if all strips are ready
 * @return true if all strips are ready, false if any is busy
 */
bool NeoPixelManager::areAllReady() const
{
    return !isAnyBusy();
}

/**
 * Set all strips to the specified RGB color
 * @param r Red component
 * @param g Green component
 * @param b Blue component
 */
void NeoPixelManager::setAllRGB(uint8_t r, uint8_t g, uint8_t b)
{
    for (auto strip : _strips)
    {
        if (strip)
        {
            strip->setAll(r, g, b);
        }
    }
}

/**
 * Set all strips to the specified RGBW color
 * @param r Red component
 * @param g Green component
 * @param b Blue component
 * @param w White component
 */
void NeoPixelManager::setAllRGBW(uint8_t r, uint8_t g, uint8_t b, uint8_t w)
{
    for (auto strip : _strips)
    {
        if (strip)
        {
            strip->setAll(r, g, b, w);
        }
    }
}

/**
 * Clear all strips
 */
void NeoPixelManager::clearAll()
{
    for (auto strip : _strips)
    {
        if (strip)
        {
            strip->clear();
        }
    }
}

/**
 * Turn off all strips (clear + updateAll)
 */
void NeoPixelManager::allOff()
{
    flushFrame(); // drivers refuse to blank a buffer that is being sent

    // Blank the virtual sources too, or syncAll() rebuilds the physical ones from them.
    for (auto vstrip : _virtualStrips)
        if (vstrip) vstrip->clear();

    clearAll();
    updateAll();
    flushFrame(); // callers read a returned allOff() as "the LEDs are dark"
}

ManagerStats NeoPixelManager::getStats() const
{
    ManagerStats stats = {0};
    stats.totalStrips = _strips.size();
    stats.lastUpdateTime = _lastUpdateTime;
    stats.updateCount = _updateCount;
    stats.errorCount = _errorCount;

    for (const auto strip : _strips)
    {
        if (strip && strip->isInitialized())
        {
            stats.activeStrips++;
            stats.totalLeds += strip->getLedCount();
        }
    }

    return stats;
}

/**
 * Print debug information about the manager and all strips
 */
void NeoPixelManager::printDebugInfo()
{
    ManagerStats stats = getStats();

    logDebugP("========================================");
    logDebugP("NeoPixel Manager - Debug Info");
    logDebugP("========================================");
    logDebugP("Initialized:     %s", _initialized ? "Yes" : "No");
    logDebugP("Total Strips:    %d", stats.totalStrips);
    logDebugP("Active Strips:   %d", stats.activeStrips);
    logDebugP("Total LEDs:      %d", stats.totalLeds);
    logDebugP("Updates:         %d", stats.updateCount);
    logDebugP("Errors:          %d", stats.errorCount);
    logDebugP("Last Update:     %d ms", stats.lastUpdateTime);
    logDebugP("Memory Usage:    %d bytes", getTotalMemoryUsage());
    logDebugP("----------------------------------------");

    for (uint32_t i = 0; i < _strips.size(); i++)
    {
        auto strip = _strips[i];
        if (strip)
        {
            logDebugP("Strip %d:", i);
            logDebugP("  Pin:     %d", strip->getDataPin());
            logDebugP("  LEDs:    %d", strip->getLedCount());
            logDebugP("  Driver:  %s", strip->getDriverName());
            logDebugP("  Init:    %s", strip->isInitialized() ? "Yes" : "No");
            logDebugP("  Busy:    %s", strip->isBusy() ? "Yes" : "No");

            auto caps = strip->getCapabilities();
            logDebugP("  Caps:    RGBW=%s DMA=%s Async=%s",
                      caps.supportsRGBW ? "Y" : "N",
                      caps.supportsDMA ? "Y" : "N",
                      caps.supportsAsync ? "Y" : "N");
        }
    }

    logDebugP("========================================");
}

/**
 * Get total memory usage of all strips
 * @return Total memory usage in bytes
 */
uint32_t NeoPixelManager::getTotalMemoryUsage() const
{
    uint32_t total = 0;
    for (const auto strip : _strips)
    {
        if (strip)
        {
            total += strip->getBufferSize();
        }
    }
    return total;
}

/**
 * Get total LED count of all strips
 * @return Total LED count
 */
uint32_t NeoPixelManager::getTotalLedCount() const
{
    uint32_t total = 0;
    for (const auto strip : _strips)
    {
        if (strip)
        {
            total += strip->getLedCount();
        }
    }
    return total;
}

/**
 * Get maximum number of supported strips based on platform
 * @return Maximum number of strips
 */
uint32_t NeoPixelManager::getMaxStrips()
{
#if defined(ARDUINO_ARCH_RP2040)
    #ifdef PICO_RP2350
    return 13; // RP2350: 11 PIO + 2 SPI
    #else
    return 9; // RP2040: 7 PIO + 2 SPI
    #endif
#elif defined(ARDUINO_ARCH_ESP32)
    #if defined(CONFIG_IDF_TARGET_ESP32S2) || defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32C5)
    return 6; // S2/S3/C5: 4 RMT TX + 2 SPI
    #elif defined(CONFIG_IDF_TARGET_ESP32C3)
    return 3; // C3: 2 RMT TX + 1 SPI (only one SPI bus)
    #elif defined(CONFIG_IDF_TARGET_ESP32C6)
    return 4; // C6: 2 RMT TX + 2 SPI
    #else
    return 10; // ESP32 original: 8 RMT TX + 2 SPI
    #endif
#else
    return 2; // Default/Other
#endif
}

/**
 * Check if resources are available for a new strip with the given protocol
 * @param protocol LED protocol
 * @return true if resources are available, false otherwise
 */
bool NeoPixelManager::checkResourcesAvailable(LedProtocol protocol)
{
    uint32_t pioUsed = 0, spiUsed = 0, rmtUsed = 0;
    countResourceUsage(pioUsed, spiUsed, rmtUsed);

    bool is1Wire = ProtocolHelper::is1Wire(protocol);
    bool isSpi = ProtocolHelper::isSPI(protocol);

#if defined(ARDUINO_ARCH_RP2040)
    if (is1Wire)
    {
    #ifdef PICO_RP2350
        return pioUsed < 11; // RP2350: max 11
    #else
        return pioUsed < 7; // RP2040: max 7
    #endif
    }
    else if (isSpi)
    {
        return spiUsed < 2;
    }
#elif defined(ARDUINO_ARCH_ESP32)
    if (is1Wire)
    {
    #if defined(CONFIG_IDF_TARGET_ESP32S2) || defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32C5)
        return rmtUsed < 4; // S2/S3/C5: 4 RMT TX channels
    #elif defined(CONFIG_IDF_TARGET_ESP32C3) || defined(CONFIG_IDF_TARGET_ESP32C6)
        return rmtUsed < 2; // C3/C6: 2 RMT TX channels
    #else
        return rmtUsed < 8; // ESP32 original: 8 RMT TX channels
    #endif
    }
    else if (isSpi)
    {
    #if defined(CONFIG_IDF_TARGET_ESP32C3)
        return spiUsed < 1; // C3: only 1 SPI bus available
    #else
        return spiUsed < 2;
    #endif
    }
#endif

    return true;
}

/**
 * Count current resource usage
 * @param pioUsed Reference to store used PIO count
 * @param spiUsed Reference to store used SPI count
 * @param rmtUsed Reference to store used RMT count
 */
void NeoPixelManager::countResourceUsage(uint32_t& pioUsed, uint32_t& spiUsed, uint32_t& rmtUsed)
{
    pioUsed = 0;
    spiUsed = 0;
    rmtUsed = 0;

    for (const auto strip : _strips)
    {
        if (strip && strip->isInitialized())
        {
            bool is1Wire = ProtocolHelper::is1Wire(strip->getProtocol());
            bool isSpi = ProtocolHelper::isSPI(strip->getProtocol());

            if (is1Wire)
            {
#if defined(ARDUINO_ARCH_RP2040)
                pioUsed++;
#elif defined(ARDUINO_ARCH_ESP32)
                rmtUsed++;
#endif
            }
            else if (isSpi)
            {
                spiUsed++;
            }
        }
    }
}

// ============================================================================
// Virtual Strip Management
// ============================================================================
/**
 * @brief Add a new virtual strip
 * @param totalLeds Number of LEDs in the virtual strip
 * @param colorOrder Color order for the virtual strip
 * @return VirtualStrip* Pointer to the newly created virtual strip, or nullptr on failure
 */
VirtualStrip* NeoPixelManager::addVirtualStrip(uint16_t totalLeds, ColorOrder colorOrder)
{
#if NEOPIXEL_ENFORCE_LIMITS
    // Check if maximum number of virtual strips reached
    if (_virtualStrips.size() >= NEOPIXEL_MAX_VIRTUAL_STRIPS)
    {
        logDebugP("NeoPixelManager: Maximum virtual strips limit reached (%d/%d)",
                  _virtualStrips.size(), NEOPIXEL_MAX_VIRTUAL_STRIPS);
        _errorCount++;
        return nullptr;
    }
#endif

    VirtualStrip* vstrip = new VirtualStrip(totalLeds, colorOrder);
    if (!vstrip)
    {
        _errorCount++;
        return nullptr;
    }

    // Attach power manager for automatic current limiting
    vstrip->setPowerManager(&_powerManager);

    _virtualStrips.push_back(vstrip);
    _mappingDirty = true; // Mapping needs rebuild
    logDebugP("NeoPixelManager: VirtualStrip added (%u LEDs)", totalLeds);
    return vstrip;
}

/**
 * @brief Attach a physical strip to a virtual strip at a given offset
 * @param vstrip Pointer to the virtual strip
 * @param pstrip Pointer to the physical strip
 * @param offset Offset within the virtual strip to attach the physical strip
 * @return true if attachment was successful
 * @return false if attachment failed
 */
bool NeoPixelManager::attachPhysicalToVirtual(VirtualStrip* vstrip, PhysicalStrip* pstrip, uint16_t offset)
{
    if (!vstrip || !pstrip)
    {
        _errorCount++;
        return false;
    }

    return vstrip->attachPhysicalStrip(pstrip, offset);
}

/**
 * @brief Get a virtual strip by index
 * @param index Index of the virtual strip
 * @return VirtualStrip* Pointer to the virtual strip, or nullptr if index is out of range
 */
VirtualStrip* NeoPixelManager::getVirtualStrip(uint32_t index)
{
    if (index >= _virtualStrips.size()) return nullptr;
    return _virtualStrips[index];
}

// ============================================================================
// Segment Management
// ============================================================================
/**
 * @brief Add a new segment
 * @param vstrip Pointer to the virtual strip
 * @param startLed Start LED index within the virtual strip
 * @param endLed End LED index within the virtual strip
 * @return Segment* Pointer to the newly created segment, or nullptr on failure
 */
Segment* NeoPixelManager::addSegment(VirtualStrip* vstrip, uint16_t startLed, uint16_t endLed)
{
#if NEOPIXEL_ENFORCE_LIMITS
    // Check if maximum number of segments reached
    if (_segments.size() >= NEOPIXEL_MAX_SEGMENTS)
    {
        logDebugP("NeoPixelManager: Maximum segments limit reached (%d/%d)",
                  _segments.size(), NEOPIXEL_MAX_SEGMENTS);
        _errorCount++;
        return nullptr;
    }
#endif

    if (!vstrip)
    {
        _errorCount++;
        return nullptr;
    }

    Segment* segment = new Segment(vstrip, startLed, endLed);
    if (!segment)
    {
        _errorCount++;
        return nullptr;
    }

    _segments.push_back(segment);
    logDebugP("NeoPixelManager: Segment added (%u-%u)", startLed, endLed);
    return segment;
}

/**
 * @brief Get a segment by index
 * @param index Index of the segment
 * @return Segment* Pointer to the segment, or nullptr if index is out of range
 */
Segment* NeoPixelManager::getSegment(uint32_t index)
{
    if (index >= _segments.size()) return nullptr;
    return _segments[index];
}

/**
 * @brief Attach an effect to a segment
 * @param segment Pointer to the segment
 * @param effect Pointer to the effect
 * @return true if attachment was successful
 * @return false if attachment failed
 */
bool NeoPixelManager::attachEffect(Segment* segment, Effect* effect)
{
    if (!segment || !effect)
    {
        _errorCount++;
        return false;
    }

    segment->setEffect(effect);
    return true;
}

// ============================================================================
// VirtualStrip Removal
// ============================================================================
/**
 * @brief Remove a VirtualStrip and all its associated Segments
 * @param vstrip Pointer to the VirtualStrip to remove
 * @return true if the VirtualStrip was found and removed
 * @return false if the VirtualStrip was not found
 */
bool NeoPixelManager::removeVirtualStrip(VirtualStrip* vstrip)
{
    if (!vstrip) return false;

    // First, remove all segments that belong to this VirtualStrip
    auto segIt = _segments.begin();
    while (segIt != _segments.end())
    {
        if (*segIt && (*segIt)->getVirtualStrip() == vstrip)
        {
            delete *segIt;
            segIt = _segments.erase(segIt);
        }
        else
        {
            ++segIt;
        }
    }

    // Drop stale Phys->Virtual mappings (this vstrip is being freed) and force a lazy rebuild,
    // else freed VirtualStrip* would dangle in _physToVirtualMap.
    _physToVirtualMap.clear();
    _mappingDirty = true;

    // Now remove the VirtualStrip itself
    for (auto it = _virtualStrips.begin(); it != _virtualStrips.end(); ++it)
    {
        if (*it == vstrip)
        {
            delete *it;
            _virtualStrips.erase(it);
            logDebugP("NeoPixelManager: VirtualStrip removed");
            return true;
        }
    }

    return false;
}

/**
 * @brief Remove a VirtualStrip by index
 * @param index Index of the VirtualStrip to remove
 * @return true if the VirtualStrip was found and removed
 * @return false if the VirtualStrip was not found
 */
bool NeoPixelManager::removeVirtualStrip(uint32_t index)
{
    if (index >= _virtualStrips.size()) return false;

    VirtualStrip* vstrip = _virtualStrips[index];
    return removeVirtualStrip(vstrip);
}

// ============================================================================
// Segment Removal
// ============================================================================
/**
 * @brief Remove a Segment
 * @param segment Pointer to the Segment to remove
 * @return true if the Segment was found and removed
 * @return false if the Segment was not found
 */
bool NeoPixelManager::removeSegment(Segment* segment)
{
    if (!segment) return false;

    for (auto it = _segments.begin(); it != _segments.end(); ++it)
    {
        if (*it == segment)
        {
            delete *it;
            _segments.erase(it);
            logDebugP("NeoPixelManager: Segment removed");
            return true;
        }
    }

    return false;
}

/**
 * @brief Remove a Segment by index
 * @param index Index of the Segment to remove
 * @return true if the Segment was found and removed
 * @return false if the Segment was not found
 */
bool NeoPixelManager::removeSegment(uint32_t index)
{
    if (index >= _segments.size()) return false;

    Segment* segment = _segments[index];
    return removeSegment(segment);
}

// ============================================================================
// Power Management
// ============================================================================

/**
 * @brief Get estimated total power consumption
 * @return Power in Watts
 */
float NeoPixelManager::getTotalPowerWatts() const
{
    float totalPower = 0.0f;

    for (auto vstrip : _virtualStrips)
    {
        if (vstrip && vstrip->getBuffer())
        {
            uint16_t ledCount = vstrip->getLedCount();
            uint8_t bytesPerPixel = vstrip->getBytesPerLed();
            const uint8_t* buffer = vstrip->getBuffer();
            uint8_t hardwareBrightness = vstrip->getHardwareBrightness();

            totalPower += _powerManager.calculatePowerWatts(buffer, ledCount, bytesPerPixel, hardwareBrightness);
        }
    }

    return totalPower;
}
