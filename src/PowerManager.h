/**
 * @file PowerManager.h
 * @brief Power/Current Management for NeoPixel LEDs
 *
 * Calculates power consumption and limits brightness to prevent
 * exceeding available current from power supply.
 *
 * Example:
 *   PowerManager pm(5000);  // 5A (5000mA) limit
 *   pm.setLedCurrent(60, 40, 40, 0);  // WS2812B: 60mA R, 40mA G, 40mA B per LED
 *
 *   // In update loop:
 *   float scale = pm.calculateBrightnessScale(strips, numStrips);
 *   // Apply scale to all brightness values
 *
 * @copyright Copyright (c) 2025 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

#pragma once
#include <stdint.h>
#include "IHardwareDriver.h"

/**
 * LED Current Profile - per-color current consumption
 */
struct LedCurrentProfile
{
    uint16_t redMA;       // Red channel max current (mA) at full brightness
    uint16_t greenMA;     // Green channel max current (mA)
    uint16_t blueMA;      // Blue channel max current (mA)
    uint16_t warmWhiteMA; // Warm white channel max current (mA), was 'whiteMA'
    uint16_t coolWhiteMA; // Cool white channel max current (mA), 0 for RGB/RGBW

    // Default: WS2812B typical values (RGB only)
    LedCurrentProfile()
        : redMA(20), greenMA(20), blueMA(20), warmWhiteMA(0), coolWhiteMA(0) {}

    // RGB-only constructor (backward compatible)
    LedCurrentProfile(uint16_t r, uint16_t g, uint16_t b)
        : redMA(r), greenMA(g), blueMA(b), warmWhiteMA(0), coolWhiteMA(0) {}

    // RGBW constructor (backward compatible - maps w to warmWhiteMA)
    LedCurrentProfile(uint16_t r, uint16_t g, uint16_t b, uint16_t w)
        : redMA(r), greenMA(g), blueMA(b), warmWhiteMA(w), coolWhiteMA(0) {}

    // RGBCCT constructor (5-channel)
    LedCurrentProfile(uint16_t r, uint16_t g, uint16_t b, uint16_t ww, uint16_t cw)
        : redMA(r), greenMA(g), blueMA(b), warmWhiteMA(ww), coolWhiteMA(cw) {}

    // Total max current per LED
    uint16_t totalMA() const
    {
        return redMA + greenMA + blueMA + warmWhiteMA + coolWhiteMA;
    }

    // Equality operator for profile comparison
    bool operator==(const LedCurrentProfile& other) const
    {
        return redMA == other.redMA && greenMA == other.greenMA &&
               blueMA == other.blueMA && warmWhiteMA == other.warmWhiteMA &&
               coolWhiteMA == other.coolWhiteMA;
    }
};

/**
 * Common LED Current Profiles
 */
namespace LedProfiles
{
    // WS2812B: 60mA max (20mA per channel, all on = white)
    static const LedCurrentProfile WS2812B(20, 20, 20);

    // SK6812 RGBW: Similar to WS2812B + white channel
    static const LedCurrentProfile SK6812_RGBW(20, 20, 20, 20);

    // APA102: Lower current per LED (configurable via global brightness)
    static const LedCurrentProfile APA102(15, 15, 15);

    // Conservative estimate (max current for 4-channel)
    static const LedCurrentProfile CONSERVATIVE(20, 20, 20, 20);

    // 5-Channel RGBCCT (RGB + Warm White + Cool White)
    static const LedCurrentProfile SK6812_RGBCCT(20, 20, 20, 20, 20);
    static const LedCurrentProfile WS2814_RGBCCT(20, 20, 20, 20, 20);
    static const LedCurrentProfile WS2805_RGBCCT(20, 20, 20, 20, 20);

    // Conservative estimate for 5-channel
    static const LedCurrentProfile CONSERVATIVE_5CH(20, 20, 20, 20, 20);

    /**
     * @brief Current profile for a protocol
     * @note A single global profile counted the white channels of an RGBW strip as 0 mA,
     *       so a mixed installation under-reported by a quarter on those strips.
     */
    inline LedCurrentProfile forProtocol(LedProtocol protocol)
    {
        if (ProtocolHelper::isSPI(protocol)) return APA102;
        switch (ProtocolHelper::getChannelCount(protocol))
        {
            case 6: // FW1906: RGB + CW + WW + unused
            case 5: return CONSERVATIVE_5CH;
            case 4: return SK6812_RGBW;
            default: return WS2812B;
        }
    }
} // namespace LedProfiles

/**
 * Power Limit Mode - how current limiting is applied
 */
enum class PowerLimitMode : uint8_t
{
    GLOBAL = 0,      // Limit total current across all strips (default)
    PER_CHANNEL = 1, // Limit current per physical output channel
    PER_LED = 2      // Limit current per individual LED
};

/**
 * Power Manager - Current Limiting for LED Strips
 */
class PowerManager
{
  public:
    /**
     * @brief Constructor
     * @param maxCurrentMA Maximum allowed current in milliamps (mA)
     */
    PowerManager(uint32_t maxCurrentMA = 5000)
        : _maxCurrentMA(maxCurrentMA),
          _enabled(true),
          _profile(LedProfiles::WS2812B),
          _lastCalculatedCurrent(0),
          _lastActualCurrent(0),
          _mode(PowerLimitMode::GLOBAL),
          _maxCurrentPerChannel(0),
          _maxCurrentPerLed(0),
          _thresholdPercent(100),
          _maxBrightnessPercent(100),
          _slewRatePercentPerSec(0),
          _currentBrightnessPercent(100.0f),
          _targetBrightnessPercent(100.0f)
    {
    }

    /**
     * @brief Set maximum allowed current
     * @param maxCurrentMA Maximum current in mA
     */
    void setMaxCurrent(uint32_t maxCurrentMA)
    {
        _maxCurrentMA = maxCurrentMA;
    }

    /**
     * @brief Get maximum allowed current
     * @return Maximum current in mA
     */
    uint32_t getMaxCurrent() const
    {
        return _maxCurrentMA;
    }

    /**
     * @brief Set LED current profile
     * @param profile Current profile for LEDs
     */
    void setLedProfile(const LedCurrentProfile& profile)
    {
        _profile = profile;
    }

    /**
     * @brief Get LED current profile
     * @return Current profile
     */
    LedCurrentProfile getLedProfile() const
    {
        return _profile;
    }

    /**
     * @brief Enable/disable power management
     * @param enabled true = limit current, false = no limiting
     */
    void setEnabled(bool enabled)
    {
        _enabled = enabled;
    }

    /**
     * @brief Check if power management is enabled
     * @return true if enabled
     */
    /**
     * @brief Current per LED as configured in ETS (0 = not configured)
     *
     * profileForProtocol() splits this across the channels the protocol actually has,
     * so a 4-channel strip and a 5-channel strip on the same device each get it right.
     */
    void setCurrentPerLedMa(uint16_t currentPerLedMa) { _userCurrentPerLedMa = currentPerLedMa; }

    /**
     * @brief Current profile to measure a strip of this protocol with
     *
     * The ETS value wins when the user configured one; the per-protocol table is the
     * fallback. Measuring with the table while ETS says otherwise silently changed the
     * measured current, which moved the limiter threshold.
     */
    LedCurrentProfile profileForProtocol(LedProtocol protocol, ColorOrder order = ColorOrder::NONE) const
    {
        if (_userCurrentPerLedMa == 0) return LedProfiles::forProtocol(protocol);

        // FW1906's wire stride includes padding. Split the LED budget over the active order.
        uint8_t channels = ProtocolHelper::getChannelCount(protocol);
        if (protocol == LedProtocol::FW1906)
        {
            if (order == ColorOrder::NONE) order = ProtocolHelper::getColorOrder(protocol);
            channels = ProtocolHelper::getChannelCount(order);
        }
        const uint16_t perChannel = (channels > 0) ? (uint16_t)(_userCurrentPerLedMa / channels) : 0;
        switch (channels)
        {
            case 5: return LedCurrentProfile(perChannel, perChannel, perChannel, perChannel, perChannel);
            case 4: return LedCurrentProfile(perChannel, perChannel, perChannel, perChannel);
            default: return LedCurrentProfile(perChannel, perChannel, perChannel, 0);
        }
    }

    bool isEnabled() const
    {
        return _enabled;
    }

    // ====================================================================
    // Power Limit Mode (Phase 1: Core Features)
    // ====================================================================

    /**
     * @brief Set power limiting mode
     * @param mode Power limit mode (GLOBAL, PER_CHANNEL, PER_LED)
     */
    void setPowerLimitMode(PowerLimitMode mode)
    {
        _mode = mode;
    }

    /**
     * @brief Get current power limiting mode
     * @return Power limit mode
     */
    PowerLimitMode getPowerLimitMode() const
    {
        return _mode;
    }

    /**
     * @brief Set maximum current per channel (for PER_CHANNEL mode)
     * @param mA Maximum current per physical output channel
     */
    void setMaxCurrentPerChannel(uint16_t mA)
    {
        _maxCurrentPerChannel = mA;
    }

    /**
     * @brief Get maximum current per channel
     * @return Maximum current per channel in mA
     */
    uint16_t getMaxCurrentPerChannel() const
    {
        return _maxCurrentPerChannel;
    }

    /**
     * @brief Set maximum current per LED (for PER_LED mode)
     * @param mA Maximum current per individual LED (typically 0-70mA)
     */
    void setMaxCurrentPerLed(uint8_t mA)
    {
        _maxCurrentPerLed = mA;
    }

    /**
     * @brief Get maximum current per LED
     * @return Maximum current per LED in mA
     */
    uint8_t getMaxCurrentPerLed() const
    {
        return _maxCurrentPerLed;
    }

    // ====================================================================
    // Soft Limiting (Phase 2: Threshold)
    // ====================================================================

    /**
     * @brief Set soft-limiting threshold percentage
     * @param percent Threshold (0-100%, default 100 = no soft limit)
     *
     * When current exceeds this percentage of the limit, start reducing
     * brightness gradually instead of hard-limiting.
     *
     * Example: With 1000mA limit and 80% threshold:
     *  - 0-800mA: No limiting
     *  - 800-1000mA: Gradual brightness reduction
     *  - >1000mA: 95 % of the limit, at most the brightness reached at the limit
     */
    void setThresholdPercent(uint8_t percent)
    {
        if (percent > 100) percent = 100;
        _thresholdPercent = percent;
    }

    /**
     * @brief Get soft-limiting threshold
     * @return Threshold percentage (0-100)
     */
    uint8_t getThresholdPercent() const
    {
        return _thresholdPercent;
    }

    // ====================================================================
    // Auto Brightness Limit (Phase 2: Brightness Cap)
    // ====================================================================

    /**
     * @brief Set the brightness at the limit (auto brightness limit)
     * @param percent Brightness the soft zone reaches at the limit (0-100%, default 100)
     *
     * NeoPixelManager scales linearly from 100 % at the threshold to this value at the limit.
     */
    void setMaxBrightnessPercent(uint8_t percent)
    {
        if (percent > 100) percent = 100;
        _maxBrightnessPercent = percent;
    }

    /**
     * @brief Get the brightness at the limit (auto brightness limit)
     * @return Percentage (0-100)
     */
    uint8_t getMaxBrightnessPercent() const
    {
        return _maxBrightnessPercent;
    }

    // ====================================================================
    // Slew Rate Control (Phase 3: Smooth Transitions)
    // ====================================================================

    /**
     * @brief Set brightness slew rate
     * @param percentPerSecond Rate of change (0-100%/s, 0 = instant)
     *
     * NeoPixelManager (GLOBAL budget): a reduction applies at once, a recovery rises by this
     * rate; 0 and 100 = at once.
     */
    void setBrightnessSlewRate(uint8_t percentPerSecond)
    {
        if (percentPerSecond > 100) percentPerSecond = 100;
        _slewRatePercentPerSec = percentPerSecond;
    }

    /**
     * @brief Get brightness slew rate
     * @return Slew rate in percent per second
     */
    uint8_t getBrightnessSlewRate() const
    {
        return _slewRatePercentPerSec;
    }

    /**
     * @brief Update slew rate controller
     * @param deltaTimeMs Time since last update in milliseconds
     *
     * Call this periodically to update the slew rate controller.
     * Updates _currentBrightnessPercent towards _targetBrightnessPercent.
     */
    void updateSlewRate(uint32_t deltaTimeMs)
    {
        if (_slewRatePercentPerSec == 0 || _currentBrightnessPercent == _targetBrightnessPercent)
        {
            return; // Instant or already at target
        }

        // Calculate maximum change allowed in this time step
        float maxChange = (_slewRatePercentPerSec * deltaTimeMs) / 1000.0f;

        // Move towards target, but not past it
        float diff = _targetBrightnessPercent - _currentBrightnessPercent;
        if (diff > maxChange)
        {
            _currentBrightnessPercent += maxChange;
        }
        else if (diff < -maxChange)
        {
            _currentBrightnessPercent -= maxChange;
        }
        else
        {
            _currentBrightnessPercent = _targetBrightnessPercent;
        }
    }

    /**
     * @brief Get current brightness after slew rate limiting
     * @return Current brightness (0.0-100.0)
     */
    float getCurrentBrightnessPercent() const
    {
        return _currentBrightnessPercent;
    }

    // ====================================================================
    // Current Calculation
    // ====================================================================

    /**
     * @brief Sum of channel value x channel current of one pixel, in units of mA/255
     * @note At most 5 x 255 x 65535 = 83,557,125; fits uint32_t.
     */
    static uint32_t pixelChannelSum(uint8_t r, uint8_t g, uint8_t b, uint8_t ww, uint8_t cw,
                                    const LedCurrentProfile& profile)
    {
        return uint32_t(r) * profile.redMA + uint32_t(g) * profile.greenMA + uint32_t(b) * profile.blueMA +
               uint32_t(ww) * profile.warmWhiteMA + uint32_t(cw) * profile.coolWhiteMA;
    }

    /// Wire layout of a serial pixel: stride, bytes per channel and the current of each channel in wire order
    struct SerialLayout
    {
        uint8_t stride;
        uint8_t channelBytes;
        uint8_t channelCount;
        uint16_t currentMa[6];
    };

    /**
     * @brief Channels of a serial pixel as the strip current is measured (order NONE = protocol default)
     */
    SerialLayout serialLayout(LedProtocol protocol, ColorOrder order) const
    {
        if (order == ColorOrder::NONE) order = ProtocolHelper::getColorOrder(protocol);
        const LedCurrentProfile profile = profileForProtocol(protocol, order);
        const uint16_t profileMa[] = {profile.redMA, profile.greenMA, profile.blueMA,
                                      profile.warmWhiteMA, profile.coolWhiteMA};
        uint8_t channels[6];
        const uint8_t packed = ProtocolHelper::orderChannels(order, 0, 1, 2, 3, 4, channels);
        SerialLayout layout{};
        layout.stride = ProtocolHelper::getBytesPerLed(protocol);
        layout.channelBytes = ProtocolHelper::getBitsPerChannel(protocol) / 8;
        layout.channelCount = (packed * layout.channelBytes <= layout.stride) ? packed : layout.stride / layout.channelBytes;
        for (uint8_t ch = 0; ch < layout.channelCount; ++ch)
            layout.currentMa[ch] = profileMa[channels[ch]];
        return layout;
    }

    /**
     * @brief Divide a summed current once and saturate to uint32_t
     * @note Dividing each channel term on its own drops up to 1 mA per channel and LED.
     */
    static uint32_t divideCurrent(uint64_t sum, uint32_t divisor)
    {
        const uint64_t ma = sum / divisor;
        return ma > UINT32_MAX ? UINT32_MAX : uint32_t(ma);
    }

    /**
     * @brief Calculate current consumption for a single pixel (5-channel)
     * @param r Red value (0-255)
     * @param g Green value (0-255)
     * @param b Blue value (0-255)
     * @param ww Warm white value (0-255)
     * @param cw Cool white value (0-255)
     * @param hardwareBrightness Hardware brightness (0-255, default 255 = full)
     *                           For APA102/SK9822: 5-bit global brightness (0-31 mapped from 0-255)
     *                           For WS2812B/SK6812: ignored (always 255)
     * @return Current in mA
     */
    uint32_t calculatePixelCurrent(uint8_t r, uint8_t g, uint8_t b, uint8_t ww, uint8_t cw, uint8_t hardwareBrightness = 255) const
    {
        // Current = sum(value x channel mA) / 255 x hardwareBrightness / 255, divided once
        return divideCurrent(uint64_t(pixelChannelSum(r, g, b, ww, cw, _profile)) * hardwareBrightness, 65025);
    }

    /**
     * @brief Calculate current consumption for a single pixel (4-channel backward compat)
     * @param r Red value (0-255)
     * @param g Green value (0-255)
     * @param b Blue value (0-255)
     * @param w White value (0-255) - mapped to warm white
     * @param hardwareBrightness Hardware brightness (0-255, default 255 = full)
     * @return Current in mA
     */
    uint32_t calculatePixelCurrent(uint8_t r, uint8_t g, uint8_t b, uint8_t w, uint8_t hardwareBrightness) const
    {
        return calculatePixelCurrent(r, g, b, w, 0, hardwareBrightness);
    }

    /**
     * @brief Calculate current consumption for a single pixel (RGB only)
     */
    uint32_t calculatePixelCurrentRGB(uint8_t r, uint8_t g, uint8_t b, uint8_t hardwareBrightness = 255) const
    {
        return calculatePixelCurrent(r, g, b, 0, 0, hardwareBrightness);
    }

    /**
     * @brief Current of a clockless (serial) strip, read from its frame buffer
     * @param buffer Driver frame buffer (serial prefix bytes such as TM1814 C1/C2 included)
     * @param numPixels Number of LEDs
     * @param protocol LED protocol
     * @param order Color order on the wire (NONE = protocol default)
     * @return Total current in mA
     * @note SPI strips encode brightness and framing per driver; measure them with calculateDriverCurrent().
     */
    uint32_t calculateStripCurrent(const uint8_t* buffer, uint16_t numPixels, LedProtocol protocol,
                                   ColorOrder order) const
    {
        if (!buffer || numPixels == 0)
            return 0;

        const SerialLayout layout = serialLayout(protocol, order);
        const uint8_t* pixel = buffer + ProtocolHelper::getSerialPrefixBytes(protocol);
        uint64_t sum = 0; // units of mA/255, divided once below
        for (uint16_t i = 0; i < numPixels; ++i, pixel += layout.stride)
        {
            // The serial drivers expand each 8-bit brightness to identical high/low bytes for 16-bit protocols.
            uint32_t pixelSum = 0; // at most 5 x 255 x 65535
            for (uint8_t ch = 0; ch < layout.channelCount; ++ch)
                pixelSum += uint32_t(pixel[ch * layout.channelBytes]) * layout.currentMa[ch];
            sum += pixelSum;
        }
        return divideCurrent(sum, 255);
    }

    /**
     * @brief Current of a clockless (serial) strip with every channel at full level
     * @return numPixels x the summed current of the channels calculateStripCurrent() reads, in mA
     */
    uint32_t maxStripCurrent(uint16_t numPixels, LedProtocol protocol, ColorOrder order) const
    {
        const SerialLayout layout = serialLayout(protocol, order);
        uint32_t pixelMa = 0; // at most 5 x 65535
        for (uint8_t ch = 0; ch < layout.channelCount; ++ch)
            pixelMa += layout.currentMa[ch];
        return divideCurrent(uint64_t(pixelMa) * numPixels, 1);
    }

    /**
     * @brief Current of a driver-decoded (SPI) strip with R, G, B at full level and full 5-bit brightness
     * @return numPixels x the summed current of the channels calculateDriverCurrent() reads, in mA
     */
    uint32_t maxDriverCurrent(uint16_t numPixels, LedProtocol protocol) const
    {
        const LedCurrentProfile profile = profileForProtocol(protocol);
        const uint32_t pixelMa = uint32_t(profile.redMA) + profile.greenMA + profile.blueMA;
        return divideCurrent(uint64_t(pixelMa) * numPixels, 1);
    }

    /**
     * @brief Current of a strip whose driver decodes its own frames (SPI: APA102 family, WS2801, LPD8806, ...)
     * @param driver Driver of the strip; LEDs it does not decode count as dark
     * @param numPixels Number of LEDs
     * @param protocol LED protocol (selects the current profile)
     * @return Total current in mA
     */
    uint32_t calculateDriverCurrent(const IHardwareDriver& driver, uint16_t numPixels, LedProtocol protocol) const
    {
        const LedCurrentProfile profile = profileForProtocol(protocol);
        uint64_t sum = 0; // units of mA/(255 x 31), divided once below
        uint8_t rgb[3];
        for (uint16_t i = 0; i < numPixels; ++i)
        {
            uint8_t scale31 = 31;
            if (!driver.getLedLevels(i, rgb, scale31)) continue;
            // at most 3 x 255 x 65535 x 31, fits uint32_t
            sum += pixelChannelSum(rgb[0], rgb[1], rgb[2], 0, 0, profile) * (scale31 > 31 ? 31u : scale31);
        }
        return divideCurrent(sum, 255u * 31u);
    }

    /**
     * @brief Calculate total current consumption
     * @param pixels Pointer to pixel buffer (RGB, RGBW, or RGBCCT)
     * @param numPixels Number of pixels
     * @param bytesPerPixel 3 for RGB, 4 for RGBW, 5 for RGBCCT
     * @param hardwareBrightness Hardware brightness (0-255, default 255 = full)
     * @return Total current in mA
     */
    /**
     * @brief Total current using an explicit profile instead of the configured one
     */
    uint32_t calculateTotalCurrent(const uint8_t* pixels, uint16_t numPixels, uint8_t bytesPerPixel,
                                   uint8_t hardwareBrightness, const LedCurrentProfile& profile) const
    {
        if (!pixels || numPixels == 0) return 0;

        uint64_t sum = 0; // units of mA/255, scaled by hardwareBrightness and divided once below
        for (uint16_t i = 0; i < numPixels; i++)
        {
            const size_t offset = (size_t)i * bytesPerPixel;
            const uint8_t ww = (bytesPerPixel >= 4) ? pixels[offset + 3] : 0;
            const uint8_t cw = (bytesPerPixel >= 5) ? pixels[offset + 4] : 0;
            sum += pixelChannelSum(pixels[offset], pixels[offset + 1], pixels[offset + 2], ww, cw, profile);
        }
        return divideCurrent(sum * hardwareBrightness, 65025);
    }

    uint32_t calculateTotalCurrent(const uint8_t* pixels, uint16_t numPixels, uint8_t bytesPerPixel, uint8_t hardwareBrightness = 255) const
    {
        return calculateTotalCurrent(pixels, numPixels, bytesPerPixel, hardwareBrightness, _profile);
    }

    /**
     * @brief Calculate brightness scale factor to stay within current limit
     * @param pixels Pointer to pixel buffer
     * @param numPixels Number of pixels
     * @param bytesPerPixel 3 for RGB, 4 for RGBW
     * @param hardwareBrightness Hardware brightness (0-255, default 255 = full)
     * @return Scale factor (0.0 to 1.0)
     *         1.0 = no limiting needed
     *         <1.0 = reduce brightness by this factor
     *
     * Not used by NeoPixelManager; applies the auto brightness limit as a cap at any load.
     */
    float calculateBrightnessScale(const uint8_t* pixels, uint16_t numPixels, uint8_t bytesPerPixel, uint8_t hardwareBrightness = 255) const
    {
        if (!_enabled)
            return 1.0f;

        // Apply auto brightness limit cap first
        float brightnessCapScale = _maxBrightnessPercent / 100.0f;

        // Calculate total current based on mode
        uint32_t totalCurrent = calculateTotalCurrent(pixels, numPixels, bytesPerPixel, hardwareBrightness);

        // Determine effective limit based on mode
        uint32_t effectiveLimit = _maxCurrentMA;
        if (_mode == PowerLimitMode::PER_CHANNEL && _maxCurrentPerChannel > 0)
        {
            // For per-channel mode, limit is per channel (simplified: assume 1 channel here)
            effectiveLimit = _maxCurrentPerChannel;
        }
        else if (_mode == PowerLimitMode::PER_LED && _maxCurrentPerLed > 0)
        {
            // For per-LED mode, limit is per LED × number of LEDs
            effectiveLimit = (uint32_t)_maxCurrentPerLed * numPixels;
        }

        // Calculate threshold (where soft-limiting starts)
        uint32_t thresholdCurrent = (effectiveLimit * _thresholdPercent) / 100;

        // No limiting needed if below threshold
        if (totalCurrent <= thresholdCurrent)
        {
            return brightnessCapScale; // Only apply brightness cap
        }

        // Calculate power scale factor
        float powerScale = 1.0f;

        if (totalCurrent <= effectiveLimit)
        {
            // Soft-limiting region (threshold to limit)
            // Apply gradual reduction using smooth curve
            // Scale linearly from 1.0 at threshold to (threshold/limit) at limit
            float excess = (float)(totalCurrent - thresholdCurrent);
            float range = (float)(effectiveLimit - thresholdCurrent);
            if (range > 0)
            {
                float t = excess / range; // 0.0 at threshold, 1.0 at limit
                // Smooth curve: start at 1.0, end at threshold/limit ratio
                float targetScale = (float)thresholdCurrent / (float)totalCurrent;
                powerScale = 1.0f - t * (1.0f - targetScale);
            }
        }
        else
        {
            // Hard limit (above limit)
            powerScale = (float)effectiveLimit / (float)totalCurrent;
        }

        // Combine power scale with brightness cap (take minimum)
        return (powerScale < brightnessCapScale) ? powerScale : brightnessCapScale;
    }

    /**
     * @brief Apply brightness scaling to pixel buffer (modifies in-place)
     * @param pixels Pointer to pixel buffer (will be modified)
     * @param numPixels Number of pixels
     * @param bytesPerPixel 3 for RGB, 4 for RGBW, 5 for RGBCCT
     * @param hardwareBrightness Hardware brightness (0-255, default 255 = full)
     * @param deltaTimeMs Time since last update (for slew rate, 0 = no slew)
     * @return true if scaling was applied, false if not needed
     *
     * Not used by NeoPixelManager, which applies its own curve (applyPowerLimit()).
     */
    bool applyCurrentLimit(uint8_t* pixels, uint16_t numPixels, uint8_t bytesPerPixel, uint8_t hardwareBrightness = 255, uint32_t deltaTimeMs = 0)
    {
        // Measure first, regardless of _enabled. Reporting the consumption and limiting it
        // are separate jobs; returning zero when limiting is off left the console showing
        // 0 mA on a running installation.
        uint32_t totalCurrent = calculateTotalCurrent(pixels, numPixels, bytesPerPixel, hardwareBrightness);
        _lastCalculatedCurrent = totalCurrent;
        _lastActualCurrent = totalCurrent;

        if (!_enabled) return false;

        // Calculate target scale factor
        float targetScale = calculateBrightnessScale(pixels, numPixels, bytesPerPixel, hardwareBrightness);
        _targetBrightnessPercent = targetScale * 100.0f;

        // Apply slew rate if enabled
        if (_slewRatePercentPerSec > 0 && deltaTimeMs > 0)
        {
            updateSlewRate(deltaTimeMs);
            targetScale = _currentBrightnessPercent / 100.0f;
        }
        else
        {
            // Instant change - update current to match target
            _currentBrightnessPercent = _targetBrightnessPercent;
        }

        if (targetScale >= 1.0f)
        {
            // No limiting needed - actual = requested
            _lastActualCurrent = totalCurrent;
            return false;
        }

        // Scale all pixel values
        for (uint16_t i = 0; i < numPixels; i++)
        {
            size_t offset = (size_t)i * bytesPerPixel;
            pixels[offset] = (uint8_t)(pixels[offset] * targetScale);         // R
            pixels[offset + 1] = (uint8_t)(pixels[offset + 1] * targetScale); // G
            pixels[offset + 2] = (uint8_t)(pixels[offset + 2] * targetScale); // B
            if (bytesPerPixel >= 4)
            {
                pixels[offset + 3] = (uint8_t)(pixels[offset + 3] * targetScale); // WW
            }
            if (bytesPerPixel >= 5)
            {
                pixels[offset + 4] = (uint8_t)(pixels[offset + 4] * targetScale); // CW
            }
        }

        // Actual current after limiting = requested * scale
        _lastActualCurrent = (uint32_t)(totalCurrent * targetScale);

        return true; // Scaling applied
    }

    /**
     * @brief Get estimated power consumption in Watts
     * @param pixels Pointer to pixel buffer (NOT used - we use cached value)
     * @param numPixels Number of pixels (NOT used - we use cached value)
     * @param bytesPerPixel 3 for RGB, 4 for RGBW (NOT used)
     * @param hardwareBrightness Hardware brightness (NOT used)
     * @param voltage Supply voltage (default 5V)
     * @return Power in Watts (based on LAST calculated current before limiting)
     *
     * NOTE: This returns the power based on the REQUESTED brightness (before limiting),
     *       not the actual scaled brightness. This shows what the LEDs WANT to draw,
     *       not what they actually draw after current limiting.
     *       Use getActualPowerWatts() to get real consumption after limiting.
     */
    float calculatePowerWatts(const uint8_t* pixels, uint16_t numPixels, uint8_t bytesPerPixel, uint8_t hardwareBrightness = 255, float voltage = 5.0f) const
    {
        // Use cached value from last applyCurrentLimit() call
        // This gives us the REQUESTED power before limiting was applied
        return (_lastCalculatedCurrent / 1000.0f) * voltage;
    }

    /**
     * @brief Get ACTUAL power consumption after current limiting
     * @param voltage Supply voltage (default 5V)
     * @return Power in Watts (based on ACTUAL current after limiting)
     *
     * This returns what the LEDs are ACTUALLY drawing after current limiting
     * has been applied. This is always <= calculatePowerWatts().
     */
    float getActualPowerWatts(float voltage = 5.0f) const
    {
        return (_lastActualCurrent / 1000.0f) * voltage;
    }

    /**
     * @brief Get last calculated current (before limiting)
     * @return Current in mA (requested)
     */
    uint32_t getLastCalculatedCurrent() const
    {
        return _lastCalculatedCurrent;
    }

    /**
     * @brief Get actual current (after limiting)
     * @return Current in mA (actual)
     */
    uint32_t getActualCurrent() const
    {
        return _lastActualCurrent;
    }

    /**
     * @brief Manually set cached current values (for global limiting)
     * @param requestedCurrent Requested current before limiting (mA)
     * @param actualCurrent Actual current after limiting (mA)
     *
     * Used by NeoPixelManager when doing global current limiting across
     * multiple VirtualStrips. Allows updating statistics after manual scaling.
     */
    void setCachedCurrentValues(uint32_t requestedCurrent, uint32_t actualCurrent)
    {
        _lastCalculatedCurrent = requestedCurrent;
        _lastActualCurrent = actualCurrent;
    }

    // ====================================================================
    // Helper Methods
    // ====================================================================

    /**
     * @brief Get default LED current profile for a protocol
     * @param protocol LED protocol
     * @return Default current profile for the protocol
     *
     * Auto-detects appropriate current profile based on LED strip type.
     */
    static LedCurrentProfile getDefaultProfile(LedProtocol protocol)
    {
        switch (protocol)
        {
            // 4-channel RGBW
            case LedProtocol::SK6812:
            case LedProtocol::SK6805:
            case LedProtocol::WS2814:
            case LedProtocol::TM1814:
                return LedProfiles::SK6812_RGBW;

            // 5-channel RGBCCT (RGB + Warm White + Cool White)
            case LedProtocol::SK6812_RGBCCT:
                return LedProfiles::SK6812_RGBCCT;
            case LedProtocol::WS2814_RGBCCT:
                return LedProfiles::WS2814_RGBCCT;
            case LedProtocol::WS2805_RGBCCT:
                return LedProfiles::WS2805_RGBCCT;

            // SPI protocols
            case LedProtocol::APA102:
            case LedProtocol::SK9822:
                return LedProfiles::APA102;

            // Default: 3-channel RGB
            case LedProtocol::WS2812B:
            default:
                return LedProfiles::WS2812B;
        }
    }

  private:
    // Core settings
    uint32_t _maxCurrentMA;     // Maximum allowed current (mA) - GLOBAL mode
    bool _enabled;              // Enable/disable power management
    uint16_t _userCurrentPerLedMa = 0; // ETS current per LED, 0 = use the per-protocol table
    LedCurrentProfile _profile; // Current profile for LEDs

    // Statistics
    mutable uint32_t _lastCalculatedCurrent; // Cached current from last calculation (BEFORE limiting)
    mutable uint32_t _lastActualCurrent;     // Cached current AFTER limiting was applied

    // Phase 1: Power Limit Modes
    PowerLimitMode _mode;           // Power limiting mode
    uint16_t _maxCurrentPerChannel; // Maximum current per channel (PER_CHANNEL mode)
    uint8_t _maxCurrentPerLed;      // Maximum current per LED (PER_LED mode)

    // Phase 2: Soft Limiting & Brightness Cap
    uint8_t _thresholdPercent;     // Soft-limiting threshold (0-100%, default 100)
    uint8_t _maxBrightnessPercent; // Brightness at the limit (0-100%, default 100)

    // Phase 3: Slew Rate Control
    uint8_t _slewRatePercentPerSec;  // Brightness change rate (%/s, 0 = instant)
    float _currentBrightnessPercent; // Current brightness (slew-rate limited)
    float _targetBrightnessPercent;  // Target brightness (from power calc)
};
