/**
 * @file NeoPixelManager.h
 * @brief Central Management for Multiple LED Strips
 *
 * NeoPixelManager is the main manager for all LED strips in the application
 *
 * @copyright Copyright (c) 2025 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

/*
 * NeoPixelManager manages:
 * - Multiple PhysicalStrips (1-Wire and SPI)
 * - Update loops
 * - Resource sharing
 * - Platform limits (max 7 PIO for RP2040, max 7 RMT for ESP32, etc.)
 *
 * Example:
 *   auto mgr = new NeoPixelManager();
 *   auto strip1 = mgr->addStrip(5, 100, WS2812B);
 *   auto strip2 = mgr->addStrip(6, 50, SK6812);
 *   mgr->init();
 *
 *   strip1->setAll(255, 0, 0);
 *   strip2->setPixel(0, 0, 255, 0);
 *   mgr->show();  // Update all strips
 */

#pragma once
#include "OpenKNX.h"
#include "PhysicalStrip.h"
#include "PowerManager.h"
#include "Segment.h"
#include "TimingMode.h"
#include "VirtualStrip.h"

#include <map>
#include <stdint.h>
#include <string>
#include <vector>

// ============================================================================
// Resource Limits Configuration
// ============================================================================

/**
 * Maximum number of physical LED strips that can be managed.
 * Can be overridden before including this header:
 *   #define NEOPIXEL_MAX_PHYSICAL_STRIPS 16
 *
 * Default: 8 (sufficient for most RP2040/ESP32 applications)
 */
#ifndef NEOPIXEL_MAX_PHYSICAL_STRIPS
    #define NEOPIXEL_MAX_PHYSICAL_STRIPS 8
#endif

/**
 * Maximum number of virtual LED strips that can be created.
 * Virtual strips are lightweight wrappers around segments of physical strips.
 *
 * Default: 4 (typical use cases)
 */
#ifndef NEOPIXEL_MAX_VIRTUAL_STRIPS
    #define NEOPIXEL_MAX_VIRTUAL_STRIPS 12
#endif

/**
 * Maximum number of segments that can be defined.
 * Segments are ranges within physical strips used by virtual strips or effects.
 *
 * Default: 16 (allows multiple segments per strip)
 */
#ifndef NEOPIXEL_MAX_SEGMENTS
    #define NEOPIXEL_MAX_SEGMENTS 16
#endif

/**
 * Enable/disable limit enforcement at runtime.
 * When enabled (1): addStrip/addVirtualStrip/addSegment will fail if limits exceeded
 * When disabled (0): Limits are only used for reserve(), exceeding them causes reallocation
 *
 * Can be overridden:
 *   #define NEOPIXEL_ENFORCE_LIMITS 0  // Disable enforcement
 *
 * Default: 1 (enabled - recommended for stability)
 */
#ifndef NEOPIXEL_ENFORCE_LIMITS
    #define NEOPIXEL_ENFORCE_LIMITS 1
#endif

// ============================================================================
// Forward declarations
// ============================================================================
class Effect;

/**
 * Statistics and debug information
 */
struct ManagerStats
{
    uint32_t totalStrips;    // Number of strips
    uint32_t activeStrips;   // Initialized strips
    uint32_t totalLeds;      // Total count of all LEDs
    uint32_t lastUpdateTime; // Last update time (ms)
    uint32_t updateCount;    // Number of updates since start
    uint32_t errorCount;     // Error counter
};

/**
 * NeoPixelManager - Central Management
 */
class NeoPixelManager
{
  public:
    inline const std::string logPrefix() { return "NeoPixelManager"; }

    NeoPixelManager();
    ~NeoPixelManager();

    // ====================================================================
    // Strip Management
    // ====================================================================
    PhysicalStrip* addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol = LedProtocol::WS2812B);
    PhysicalStrip* addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol, DriverType driverType);
    PhysicalStrip* addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol, ColorOrder colorOrder);
    PhysicalStrip* addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol, DriverType driverType, ColorOrder colorOrder);
    PhysicalStrip* addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol, ColorOrder colorOrder, TimingMode timingMode);
    PhysicalStrip* addStrip(uint32_t pin, uint16_t ledCount, LedProtocol protocol, DriverType driverType, ColorOrder colorOrder, TimingMode timingMode);
    PhysicalStrip* addSpiStrip(uint32_t mosiPin, uint32_t sckPin, uint16_t ledCount, LedProtocol protocol);
    PhysicalStrip* addSpiStrip(uint32_t mosiPin, uint32_t sckPin, uint16_t ledCount, LedProtocol protocol, DriverType driverType);
    PhysicalStrip* addSpiStrip(uint32_t mosiPin, uint32_t sckPin, uint16_t ledCount, LedProtocol protocol, ColorOrder colorOrder);
    PhysicalStrip* addSpiStrip(uint32_t mosiPin, uint32_t sckPin, uint16_t ledCount, LedProtocol protocol, DriverType driverType, ColorOrder colorOrder);
    PhysicalStrip* addSpiStrip(uint32_t mosiPin, uint32_t sckPin, uint16_t ledCount, LedProtocol protocol, ColorOrder colorOrder, uint32_t frequencyHz);
    bool removeStrip(PhysicalStrip* strip);
    PhysicalStrip* getStrip(uint32_t index);
    uint32_t getStripCount() const { return _strips.size(); }

    PhysicalStrip* findStripByPin(uint32_t pin);

    // ====================================================================
    // Initialization & Control
    // ====================================================================
    bool init();
    bool isInitialized() const { return _initialized; }
    void reset();
    uint32_t getErrorCount() const { return _errorCount; }

    /**
     * @brief Enable or disable suppression of unchanged physical frames
     * @note Disabled by default. Enabling avoids physical transfers for unchanged frames.
     */
    void setUnchangedFrameSuppression(bool enabled) { _suppressUnchangedFrames = enabled; }
    bool getUnchangedFrameSuppression() const { return _suppressUnchangedFrames; }

    // ====================================================================
    // Update Control (4-Phase Pipeline)
    // ====================================================================
    /// Interval for the idle refresh, well below the seconds a clone needs to fall into demo mode.
    static constexpr uint32_t kOffRefreshIntervalMs = 5000;

    /**
     * @brief Re-send the frame on strips configured for it while output is off
     */
    void loopOffRefresh();

    void update(uint32_t deltaTime);        // Phase 1-4: Full pipeline (non-blocking)
    void updateEffects(uint32_t deltaTime); // Phase 1: Effect calculations only
    void applyPowerLimit();                 // Phase 2: Global power scaling
    void measureCurrentOnly();              // Consumption only, used while limiting is off
    bool syncAll();                         // Phase 3: VirtualStrip → PhysicalStrip
    bool showAll();                         // Phase 4: Hardware transfer, one step per call
    bool updateAll();                       // Phase 2-4: Convenience method

    /// True while a frame started by showAll() is still on the wire.
    bool isFrameInFlight() const { return _framePhase != FramePhase::Idle; }

    /// Number of updateAll() calls that returned because the previous frame was still in flight (wraps).
    uint32_t getStaleUpdateCount() const { return _staleUpdateCount; }

    /**
     * @brief Drive the in-flight frame to completion, blocking
     * @param timeoutMs Overall budget, 0 = derive from the strips' own frame deadlines
     *
     * Only where the frame must be on the LEDs before continuing (pending restart, console).
     * Never from the render path.
     */
    bool flushFrame(uint32_t timeoutMs = 0);

    bool isAnyBusy() const;
    bool areAllReady() const;

    // ====================================================================
    // Virtual Strip Management (NEW)
    // ====================================================================
    VirtualStrip* addVirtualStrip(uint16_t totalLeds, ColorOrder colorOrder = ColorOrder::RGB);
    bool attachPhysicalToVirtual(VirtualStrip* vstrip, PhysicalStrip* pstrip, uint16_t offset);
    VirtualStrip* getVirtualStrip(uint32_t index);
    uint32_t getVirtualStripCount() const { return _virtualStrips.size(); }
    bool removeVirtualStrip(VirtualStrip* vstrip);
    bool removeVirtualStrip(uint32_t index);

    // ====================================================================
    // Segment Management (NEW)
    // ====================================================================
    Segment* addSegment(VirtualStrip* vstrip, uint16_t startLed, uint16_t endLed);
    Segment* getSegment(uint32_t index);
    uint32_t getSegmentCount() const { return _segments.size(); }
    bool removeSegment(Segment* segment);
    bool removeSegment(uint32_t index);
    bool attachEffect(Segment* segment, Effect* effect);

    // ====================================================================
    // Convenience Functions
    // ====================================================================
    void setAllRGB(uint8_t r, uint8_t g, uint8_t b);
    void setAllRGBW(uint8_t r, uint8_t g, uint8_t b, uint8_t w);
    void clearAll();
    void allOff();

    // ====================================================================
    // Statistics & Debug
    // ====================================================================
    ManagerStats getStats() const;
    void printDebugInfo();

    // ====================================================================
    // Performance Monitoring (NEW!)
    // ====================================================================
    uint32_t getTotalMemoryUsage() const;
    uint32_t getTotalLedCount() const;
    static uint32_t getMaxStrips();

    // ====================================================================
    // Power Management (NEW!)
    // ====================================================================

    /**
     * @brief Get power manager
     * @return Pointer to PowerManager
     */
    PowerManager* getPowerManager() { return &_powerManager; }

    /**
     * @brief Set maximum current limit
     * @param maxCurrentMA Maximum current in milliamps
     */
    void setMaxCurrent(uint32_t maxCurrentMA) { _powerManager.setMaxCurrent(maxCurrentMA); }

    /**
     * @brief Enable/disable power management
     * @param enabled true = limit current, false = no limiting
     */
    void setPowerManagementEnabled(bool enabled) { _powerManager.setEnabled(enabled); }

    /**
     * @brief Get estimated total power consumption
     * @return Power in Watts
     */
    float getTotalPowerWatts() const;

    /**
     * @brief Get global power statistics (all strips combined)
     * @param currentMa Output: Total current in mA
     * @param limitMa Output: Configured limit in mA
     * @param loadPercent Output: Load percentage (0-100)
     */
    void getGlobalPowerStats(uint32_t& currentMa, uint32_t& limitMa, uint8_t& loadPercent) const
    {
        currentMa = _globalCurrentMa;
        limitMa = _globalLimitMa;
        loadPercent = _globalLoadPercent;
    }

    /** @brief true if the last applyPowerLimit() reduced the brightness of at least one strip. */
    bool isPowerLimitActive() const { return _powerLimitActive; }

    /** @brief true if any frame since the previous call reduced the brightness; clears the latch. */
    bool takePowerLimitSeen()
    {
        const bool seen = _powerLimitSeen;
        _powerLimitSeen = false;
        return seen;
    }

    /**
     * @brief Estimated current of one physical strip from its frame buffer, before limiting
     * @return Current in mA (SPI strips decoded by their driver)
     */
    uint32_t measureStripCurrent(PhysicalStrip* strip) const;

    /**
     * @brief Estimated current of one physical strip with every channel at full level
     * @return Current in mA, with the profile and channels measureStripCurrent() uses
     */
    uint32_t measureStripMaxCurrent(PhysicalStrip* strip) const;

    /**
     * @brief Reference of the load percentage of a strip
     * @return Own limit of a strip limited on its own; the strip's maximum current for a strip that
     *         shares the device budget or has no limit; 0 if the strip was not measured yet
     */
    uint32_t getStripLoadReferenceMa(PhysicalStrip* strip) const
    {
        auto it = _stripPowerCache.find(strip);
        return it != _stripPowerCache.end() ? it->second.referenceMa : 0;
    }

    /**
     * @brief Get power statistics for a specific PhysicalStrip
     * @param strip Physical strip pointer
     * @param currentMa Output: Current in mA
     * @param limitMa Output: Configured limit in mA
     * @param loadPercent Output: Load percentage (0-100) of getStripLoadReferenceMa()
     * @return true if strip found in cache, false otherwise
     */
    bool getStripPowerStats(PhysicalStrip* strip, uint32_t& currentMa, uint32_t& limitMa, uint8_t& loadPercent) const
    {
        auto it = _stripPowerCache.find(strip);
        if (it != _stripPowerCache.end())
        {
            currentMa = it->second.currentMa;
            limitMa = it->second.limitMa;
            loadPercent = it->second.loadPercent;
            return true;
        }
        return false;
    }

  private:
    std::vector<PhysicalStrip*> _strips;       // Physical strips
    std::vector<VirtualStrip*> _virtualStrips; // Virtual strips
    std::vector<Segment*> _segments;           // Segments
    bool _initialized;                         // Initialization state of manager
    uint32_t _lastUpdateTime;                  // Last update time in milliseconds
    uint32_t _updateCount;                     // Number of updates since start
    uint32_t _errorCount;                      // Error counter
    bool _suppressUnchangedFrames = false;      // Skip physical transfers when frame bytes did not change
    uint32_t _staleUpdateCount = 0;              // updateAll() calls skipped on an in-flight frame

    // Frame state machine: showAll() used to transmit a whole frame in one call, blocking the
    // caller for payload + latch. It is now started and polled across later calls.
    enum class FramePhase : uint8_t
    {
        Idle,      ///< no transfer running; the buffers are free to be rewritten
        Parallel,  ///< strips without a transport restriction, all in flight at once
        Exclusive  ///< TXS0108E strips, one at a time, after every parallel frame finished
    };

    FramePhase _framePhase = FramePhase::Idle;
    std::vector<PhysicalStrip *> _startedStrips; ///< parallel strips awaiting completion
    uint32_t _exclusiveIndex = 0;                ///< next _strips index for the exclusive phase
    PhysicalStrip *_exclusiveActive = nullptr;   ///< exclusive strip currently on the wire
    uint32_t _frameStartMs = 0;
    uint32_t _phaseDeadlineMs = 0;               ///< absolute deadline of the running phase
    bool _frameSuccess = true;

    bool beginFrame();      ///< start every parallel strip, enter Parallel (or Exclusive when none)
    bool advanceParallel(); ///< poll the parallel strips, then hand over to the exclusive phase
    bool advanceExclusive(); ///< finish the running exclusive strip and start the next one
    void finishFrame();      ///< back to Idle, update statistics
    PowerManager _powerManager;                // Power/Current management

    // Power monitoring cache (per-strip values for PER_CHANNEL mode)
    struct StripPowerStats
    {
        uint32_t currentMa;  // Current consumption in mA
        uint32_t limitMa;    // Configured limit in mA
        uint8_t loadPercent; // Load percentage (0-100) of referenceMa
        uint32_t referenceMa; // Own limit, or the strip's maximum current without one
    };
    /**
     * @brief Stats of one strip; the load refers to its own limit, or without one to its maximum current
     * @param ownLimitMa Limit the strip is dimmed to on its own; 0 when it shares the device budget or has no limit
     */
    StripPowerStats makeStripStats(PhysicalStrip* strip, uint32_t currentMa, uint32_t limitMa, uint32_t ownLimitMa) const;
    mutable std::map<PhysicalStrip*, StripPowerStats> _stripPowerCache; // Cache per PhysicalStrip
    // Limiting switched off: measure at the reporting cadence instead of once per frame.
    static constexpr uint32_t kIdleCurrentMeasureIntervalMs = 1000;
    uint32_t _lastIdleCurrentMeasureMs = 0;
    // GLOBAL budget: scale after the ABL slew (reductions apply at once, recovery is slewed)
    float _globalAblScale = 1.0f;
    bool _powerLimitActive = false;
    bool _powerLimitSeen = false; // latched until takePowerLimitSeen()
    uint32_t _globalAblMs = 0;
    // Strips limited on their own: scale after the strip's ABL slew, same rule as the GLOBAL budget
    struct StripAblSlew
    {
        float scale = 1.0f;
        uint32_t ms = 0;
    };
    std::map<PhysicalStrip*, StripAblSlew> _stripAblSlew;

    mutable uint32_t _globalCurrentMa = 0;                              // Global total current (all strips)
    mutable uint32_t _globalLimitMa = 0;                                // Global limit
    mutable uint8_t _globalLoadPercent = 0;                             // Global load percentage

    // Performance optimization: Physical→Virtual mapping lookup table
    // Pre-computed to avoid O(n²) nested loops in power limiting
    std::map<PhysicalStrip*, std::vector<VirtualStrip*>> _physToVirtualMap;
    bool _mappingDirty; // Flag: mapping needs rebuild

    // Private helper methods
    bool checkResourcesAvailable(LedProtocol protocol);                               // Check if resources are available for new strip
    void countResourceUsage(uint32_t& pioUsed, uint32_t& spiUsed, uint32_t& rmtUsed); // Count current resource usage
    void applyScaleToBuffer(VirtualStrip* vstrip, float scale);                       // Apply brightness scale to VirtualStrip buffer
    void rebuildPhysToVirtualMapping();                                               // Rebuild Physical→Virtual mapping table
    void applyPowerLimitToStrip(PhysicalStrip* phys, uint32_t stripLimit);            // Apply power limit to a specific PhysicalStrip
    bool applyScaleToPhysicalBuffer(PhysicalStrip* phys, float scale);                // Scale a PhysicalStrip buffer; false for SPI strips (left unscaled)
    bool applyOwnStripLimits();                                                       // Limit strips with their own limit, any global mode
    float slewGlobalScale(float target);                                              // ABL slew for the GLOBAL budget scale
    float slewStripScale(PhysicalStrip* phys, float target, uint8_t rate);           // ABL slew for one strip limited on its own
};
