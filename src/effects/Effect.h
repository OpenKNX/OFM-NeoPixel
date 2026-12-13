/**
 * @file Effect.h
 * @brief Base Effect Interface
 *
 * This is the base class for all effects.
 *
 * @copyright Copyright (c) 2025 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */

/*
 * Effect state rules - several segments can run the same effect in one frame:
 * - Config lives in segment->getConfig(), runtime state in segment->getState().
 * - Small effect-typed state (timers, positions, hue, flags): a plain struct in
 *   segment->effectScratch<T>() (EFFECT_SCRATCH_SIZE bytes, all-zero on a fresh start).
 * - State that does not fit (buffers): members plus EFFECT_PER_SEGMENT_INSTANCE(Type);
 *   a segment gets its own instance when the pool instance already renders another segment.
 *   The rendering instance is reconstructed (fresh state) on Segment::resetEffectState().
 * - Buffers sized by the matrix: EffectBuffer + EffectGrid (EffectGrid.h), allocated on the
 *   first frame after a geometry change or reconstruct, never per frame.
 * - Everything else is member-free: one pool instance (EffectPool) serves all segments.
 * - isDone() and the parameter API can be called on the pool instance: they must not use
 *   members. Callers outside the Segment run onEnter() via Segment::enterEffect().
 */

#pragma once

#include "ParameterType.h"
#include <new>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// ====================================================================
// Multi-Language Helper Macro
// ====================================================================
/**
 * @brief Compile the parameter description texts into the firmware
 *
 * Parameter descriptions are build-time documentation, not runtime data: the
 * ETS help files under src/Baggages/Help_de are generated from these literals
 * by scripts/Build-EffectParameters.ps1, which parses the headers as text and
 * never looks at the binary. No caller of getParameterDescription() exists in
 * any product, but the method is virtual, so the linker cannot drop it and its
 * texts stay in flash - about 20 KB on a full effect set.
 *
 * Default off. Set -D NEOPIXEL_EFFECT_PARAM_DESCRIPTIONS=1 to keep the texts in
 * the image, e.g. when adding a console command that prints them.
 */
#ifndef NEOPIXEL_EFFECT_PARAM_DESCRIPTIONS
    #define NEOPIXEL_EFFECT_PARAM_DESCRIPTIONS 0
#endif

/**
 * @brief Helper macro for multi-language parameter descriptions
 * @param de_text German text
 * @param en_text English text
 * @return Selected text based on language parameter, or nullptr when the
 *         descriptions are compiled out - the same value the Effect base class
 *         returns for an effect that implements no descriptions at all
 *
 * Usage:
 *   return PARAM_DESC_DE_EN("Deutscher Text", "English text");
 */
#if NEOPIXEL_EFFECT_PARAM_DESCRIPTIONS
    #define PARAM_DESC_DE_EN(de_text, en_text) \
        (lang && strcmp(lang, "de") == 0 ? (de_text) : (en_text))
#else
    // must not name the literals at all - even a discarded reference keeps them
    #define PARAM_DESC_DE_EN(de_text, en_text) ((const char*)nullptr)
#endif

/**
 * @brief Short parameter label for the ETS parameter row, German and English (getParameterLabel(), see Effect)
 * Build-time text like PARAM_DESC_DE_EN: compiled in only with NEOPIXEL_EFFECT_PARAM_DESCRIPTIONS.
 */
#if NEOPIXEL_EFFECT_PARAM_DESCRIPTIONS
    #define PARAM_LABEL_DE_EN(de_text, en_text) \
        (lang && strcmp(lang, "de") == 0 ? (de_text) : (en_text))
#else
    #define PARAM_LABEL_DE_EN(de_text, en_text) ((const char*)nullptr)
#endif
/**
 * Macro for multi-language effect names
 * @param de_name German effect name
 * @param en_name English effect name
 * @return Selected name based on language parameter
 *
 * Usage:
 *   return EFFECT_NAME_DE_EN("Feuer", "Fire");
 */
#define EFFECT_NAME_DE_EN(de_name, en_name) \
    (lang && strcmp(lang, "de") == 0 ? (de_name) : (en_name))

/**
 * Macro for multi-language effect descriptions
 * @param de_desc German effect description
 * @param en_desc English effect description
 * @return Selected description based on language parameter
 *
 * Usage:
 *   return EFFECT_DESC_DE_EN("Deutscher Text", "English text");
 */
#define EFFECT_DESC_DE_EN(de_desc, en_desc) \
    (lang && strcmp(lang, "de") == 0 ? (de_desc) : (en_desc))
// Forward declaration
class Segment;

/**
 * @brief Mark an effect whose members hold per-segment state (buffers).
 * @note Use inside the public section; the instance is allocated by the Segment at effect selection, never per frame.
 */
#define EFFECT_PER_SEGMENT_INSTANCE(Type)                                                          \
    size_t instanceSize() const override                                                           \
    {                                                                                              \
        static_assert(alignof(Type) <= 4, "per-segment effect storage is 4-byte aligned");         \
        return sizeof(Type);                                                                       \
    }                                                                                              \
    Effect* constructAt(void* mem) const override { return new (mem) Type(); }                     \
    void reconstruct() override                                                                    \
    {                                                                                              \
        this->~Type();                                                                             \
        new (this) Type();                                                                         \
    }

/**
 * Effect - Base class for NeoPixel Effects (state rules: see top of file)
 */
class Effect
{
  public:
    /**
     * Virtual Destructor
     */
    virtual ~Effect() = default;

    /**
     * Get effect name
     * @param lang Language code ("de" or "en"), nullptr for default (English)
     * @return Human-readable effect name
     */
    virtual const char* getName(const char* lang = nullptr)
    {
        return lang && strcmp(lang, "de") == 0 ? "Unbekannt" : "Unknown";
    }

    /**
     * Get effect description
     * @param lang Language code ("de" or "en"), nullptr for default (English)
     * @return Brief description of what the effect does
     */
    virtual const char* getDescription(const char* lang = nullptr)
    {
        return lang && strcmp(lang, "de") == 0 ? "Keine Beschreibung" : "No description";
    }

    /**
     * Update effect animation
     *
     * @param segment The segment to animate (contains config & state)
     * @param deltaTime Time difference since last update in ms
     */
    virtual void update(Segment* segment, uint32_t deltaTime) = 0;

    /**
     * Reset effect state (for stateful effects)
     */
    virtual void reset() {}

    /** Called when this effect is freshly assigned to a segment; from outside the Segment use Segment::enterEffect(). */
    virtual void onEnter(Segment* segment) {}

    /** Called before this effect is replaced or removed from a segment. */
    virtual void onExit(Segment* segment) {}

    /** Called when a paused effect resumes without resetting its runtime state. */
    virtual void onResume(Segment* segment) {}

    /**
     * @brief Check if effect is done
     *
     * For finite effects (e.g. one-shot): true when done
     * For infinite effects (e.g. loop): false
     *
     * @param segment The segment
     * @return true if effect completed
     */
    virtual bool isDone(const Segment* segment) const
    {
        return false; // Default: Infinite
    }

    /**
     * @brief Rate of the segment's effect time (Segment::getEffectTime()): 128 = real time, 255 = about double
     * @note An effect that derives its picture from the effect time alone renders the same frame on every
     *       Effektkette device with the same time.
     */
    virtual uint8_t timeScale(const Segment* segment) const { return 128; }

    // ====================================================================
    // Parameter Introspection API (Self-Describing Effects)
    // ====================================================================

    /**
     * @brief Get number of custom parameters
     * @return Parameter count (0 = no custom params)
     */
    virtual uint8_t getParameterCount() const { return 0; }

    /**
     * @brief Get parameter name
     * @param index Parameter index (0..count-1)
     * @return Parameter name or nullptr
     */
    virtual const char* getParameterName(uint8_t index) const { return nullptr; }

    /**
     * @brief Get parameter type
     * @param index Parameter index
     * @return ParameterType enum
     */
    virtual ParameterType getParameterType(uint8_t index) const { return ParameterType::PARAM_UINT8; }

    /**
     * @brief Get parameter default value
     * @param index Parameter index
     * @return Default value (packed in uint32_t)
     */
    virtual uint32_t getParameterDefault(uint8_t index) const { return 0; }

    /**
     * @brief Default text for a PARAM_STRING parameter (nullptr/empty = no default).
     * getParameterDefault() can't carry a string, so string effects expose their
     * default here. Cue authoring seeds the cue's text with this when none is set,
     * so "no text configured" shows the effect's intended text instead of nothing.
     * @param index Parameter index
     * @return Default text, or nullptr if none
     */
    virtual const char* getParameterDefaultText(uint8_t index) const { return nullptr; }

    /**
     * @brief Get parameter description (multi-language)
     * @param index Parameter index (0..count-1)
     * @param lang Language code ("de" or "en"), default: "de"
     * @return Parameter description or nullptr
     */
    virtual const char* getParameterDescription(uint8_t index, const char* lang = "de") const { return nullptr; }

    /*
     * Parameter label (short text of the ETS parameter row): every effect with parameters defines
     *   const char* getParameterLabel(uint8_t index, const char* lang = "de") const
     * with one PARAM_LABEL_DE_EN("Geschwindigkeit", "Speed") per index. Not virtual and not called by the firmware, so it
     * costs no flash; scripts/Build-EffectParameters.ps1 reads the literals from the header and stops on a missing label.
     */

    /**
     * @brief Get parameter minimum value
     * @param index Parameter index
     * @return Minimum value (packed in uint32_t)
     */
    virtual uint32_t getParameterMin(uint8_t index) const { return 0; }

    /**
     * @brief Get parameter maximum value
     * @param index Parameter index
     * @return Maximum value (packed in uint32_t)
     */
    virtual uint32_t getParameterMax(uint8_t index) const { return 255; }

    /**
     * @brief Get parameter value from segment
     * @param segment The segment
     * @param index Parameter index
     * @return Parameter value (packed in uint32_t)
     */
    virtual uint32_t getParameter(const Segment* segment, uint8_t index) const { return 0; }

    /**
     * @brief Set parameter value in segment
     * @param segment The segment
     * @param index Parameter index
     * @param value New value
     */
    virtual void setParameter(Segment* segment, uint8_t index, uint32_t value) {}

    /**
     * @brief Get enum value name (for PARAM_ENUM only)
     * @param paramIndex Parameter index
     * @param enumValue Enum value
     * @return Name or nullptr
     */
    virtual const char* getEnumValueName(uint8_t paramIndex, uint8_t enumValue) const { return nullptr; }

    /**
     * @brief Get enum value count (for PARAM_ENUM only)
     * @param paramIndex Parameter index
     * @return Number of enum values
     */
    virtual uint8_t getEnumValueCount(uint8_t paramIndex) const { return 0; }

    /**
     * @brief Initialize parameters with default values
     *
     * Calls setParameter() for each parameter with getParameterDefault()
     * Should be called once when effect is assigned to segment.
     *
     * @param segment The segment to initialize
     */
    virtual void initializeDefaults(Segment* segment)
    {
        if (!segment) return;

        uint8_t count = getParameterCount();
        for (uint8_t i = 0; i < count; i++)
        {
            uint32_t defaultValue = getParameterDefault(i);
            setParameter(segment, i, defaultValue);
        }
    }

    // Runtime state: segment->getState() / effectScratch<T>(), or members with EFFECT_PER_SEGMENT_INSTANCE.

    /** @brief sizeof the effect when its members hold per-segment state, 0 for a member-free effect. */
    virtual size_t instanceSize() const { return 0; }

    /** @brief Construct a fresh instance of the same type in mem (instanceSize() bytes), only with instanceSize() > 0. */
    virtual Effect* constructAt(void* /*mem*/) const { return nullptr; }

    /** @brief Destroy and construct this instance in place (fresh state), only with instanceSize() > 0. */
    virtual void reconstruct() {}

    // ====================================================================
    // 2D / 3D Capability Extension
    // ====================================================================

    /**
     * @brief Dimension capabilities bitmask.
     * Bit 0 = 1D, Bit 1 = 2D, Bit 2 = 3D.
     * Default: DIM_1D only.
     */
    enum EffectDim : uint8_t
    {
        DIM_1D = 0x01,
        DIM_2D = 0x02,
        DIM_3D = 0x04,
    };

    /**
     * @brief Return supported dimensions (bitmask of EffectDim).
     * Override to advertise 2D/3D support.
     * Default: 1D only.
     */
    virtual uint8_t getCapabilities() const { return DIM_1D; }

    /**
     * @brief 2D update — called instead of update() when segment has 2D geometry
     * and this effect advertises DIM_2D capability.
     *
     * Default implementation calls update() so all existing 1D effects work on
     * 2D segments without change (rendered line by line).
     */
    virtual void update2D(Segment* segment, uint32_t deltaTime) { update(segment, deltaTime); }

    /**
     * @brief 3D update — called instead of update() when segment has 3D geometry
     * and this effect advertises DIM_3D capability.
     * Default falls back to update2D().
     */
    virtual void update3D(Segment* segment, uint32_t deltaTime) { update2D(segment, deltaTime); }

    /**
     * @brief Helper: does this effect support 2D rendering?
     */
    bool supports2D() const { return (getCapabilities() & DIM_2D) != 0; }

    /**
     * @brief Helper: does this effect support 3D rendering?
     */
    bool supports3D() const { return (getCapabilities() & DIM_3D) != 0; }

  private:
    friend class Segment;
    uint8_t _poolUsers = 0; ///< Segments rendering with this pool instance (per-instance effects only)
};
