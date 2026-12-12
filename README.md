# OFM-NeoPixel

**Version:** 0.4.0  
**Platform:** OpenKNX (RP2040, RP2350, ESP32-S3)  
**License:** GNU GPL v3.0  
**Author:** Erkan Çolak

A high-performance, hardware-optimized LED control library for addressable RGB/RGBW/RGBCCT strips on OpenKNX devices with **self-describing effects**, **pooled effects with per-segment state**, **2D/3D matrix geometry**, an **Effektmanager cue sequencer**, **distributed cross-device rendering (Effektkette)**, **per-strip power management**, and **Human Centric Lighting (HCL)**.

---

## Documentation

| Document | What's inside |
|----------|---------------|
| [Quickstart](doc/Quickstart.md) | Get a strip running in minutes |
| [Effects](doc/Effects.md) | Catalogue of all 33 effects and their parameters |
| [Effektmanager & Effektkette](doc/EM-Cue-Effektkette.md) | Cue sequencer + distributed cross-device rendering |
| [Developer Guide](doc/Developer.md) | API reference + full console-command reference |
| [Architecture](doc/Architecture.md) | System design & data-flow diagrams |
| [Effects Porting](doc/Effects-Porting.md) | Write or port your own effects |

---

## Table of Contents

- [Documentation](#documentation)
- [Overview](#overview)
- [Key Features](#key-features)
- [Quick Start](#quick-start)
- [Architecture](#architecture)
  - [System Overview](#system-overview)
  - [PhysicalStripConfig Architecture](#physicalstripconfig-architecture-new)
  - [Data Flow with Global Power Management](#data-flow-with-global-power-management)
  - [Memory Layout](#memory-layout)
  - [ColorOrder Architecture](#colororder-architecture)
- [Installation](#installation)
- [Hardware Support](#hardware-support)
  - [Supported Microcontrollers](#supported-microcontrollers)
  - [Supported LED Protocols](#supported-led-protocols)
  - [Wiring](#wiring)
  - [Power Considerations](#power-considerations)
  - [Timing Modes](#timing-modes)
  - [GPIO Optimizations](#gpio-optimizations)
- [Console Commands](#console-commands)
  - [Core Commands](#core-commands)
  - [Physical Strip Commands](#physical-strip-commands)
  - [Physical Strip Config Commands](#physical-strip-config-commands)
  - [Virtual Strip Commands](#virtual-strip-commands)
  - [Segment Commands](#segment-commands)
  - [Effect Commands](#effect-commands)
  - [Effektmanager & Cue Commands](#effektmanager--cue-commands)
  - [Effektkette (Chain) Commands](#effektkette-chain-commands)
- [API Reference](#api-reference)
- [Examples](#examples)
- [Performance](#performance)
- [2D / 3D Matrix Support](#2d--3d-matrix-support)
- [Effektmanager (Cue Sequencer)](#effektmanager-cue-sequencer)
- [Effektkette (Distributed Rendering)](#effektkette-distributed-rendering)
- [Power Management & Current Limiting](#power-management--current-limiting)
  - [How It Works](#how-it-works)
  - [LED Current Profiles](#led-current-profiles)
  - [Configuration](#configuration)
  - [Advanced Power Management Features](#advanced-power-management-features)
  - [Per-Strip Power Limit Override](#per-strip-power-limit-override)
  - [Power Monitoring](#power-monitoring)
  - [Practical Examples](#practical-examples)
- [Human Centric Lighting (HCL)](#human-centric-lighting-hcl)
  - [Overview](#hcl-overview)
  - [HCL Modes](#hcl-modes)
  - [Configuration](#hcl-configuration)
  - [Curve Types](#hcl-curve-types)
  - [API Usage](#hcl-api-usage)
- [Troubleshooting](#troubleshooting)
- [Contributing](#contributing)
- [License](#license)
- [Credits](#credits)

---

## Overview

OFM-NeoPixel provides a three-layer architecture for managing addressable LED strips:

1. **PhysicalStrip** - Hardware abstraction for individual LED strips
2. **VirtualStrip** - Logical composition of multiple physical strips
3. **Segment** - Effect zones with independent animations

This design enables complex LED configurations with minimal CPU overhead through hardware acceleration (PIO/DMA on RP2040, RMT on ESP32).

### What Makes This Library Different?

- **Hardware Accelerated**: Zero CPU overhead during LED updates (DMA/PIO/RMT)
- **Pooled Effects**: one effect instance for all segments, runtime state per segment (a buffer effect gets its own instance on a segment when the pool instance already renders another one)
- **Self-Describing Effects**: Auto-generated UI, console commands, and documentation
- **Multi-Strip Composition**: Combine multiple physical strips into one logical strip
- **Platform Optimized**: RP2040 (PIO/DMA), RP2350 (PIO/DMA), ESP32-S3 (RMT)
- **Fine-Grained Timing Control**: 11 timing modes for compatibility (640-1000 kHz)
- **Overclock Safe**: Automatic clock detection, works at any CPU frequency
- **2D / 3D Matrix Geometry**: Any `Segment` can be declared as a 2D (width×height) or 3D (width×height×depth) LED matrix using `setGeometry()`. `setPixelXY(x, y)` and `setPixelXYZ(x, y, z)` handle topology-aware coordinate mapping (serpentine rows/columns, linear, 3D stacked). Effects route automatically via `update2D()` / `update3D()` — existing 1D effects fall back gracefully.
- **Effektkette (Distributed Rendering)**: Segments on separate KNX devices can form a virtual band. The Master segment sends a 6-byte sync telegram; each Slave renders only its local window at the correct phase offset. `getLength()` returns the virtual total length so all effects compute in the full virtual space transparently — zero effect code changes required.

---

## Key Features

### PhysicalStripConfig Architecture (NEW)

- **Three-Tier Hierarchy**: DriverConfig -> PhysicalStripConfig -> VirtualStripConfig
- **Driver-Defined Limits**: Hardware-specific constraints (e.g. APA102 brightness 0-31)
- **Type-Safe Configuration**: Validated config structs with range checking
- **Persistent Storage Ready**: EEPROM/Flash support for config persistence
- **Console Configuration**: Runtime changes via `neo phys config` commands
- **Config Versioning**: Future-proof config format with version tracking
- **Gamma Correction**: Optional gamma correction for improved color accuracy
- **Skip First LEDs**: Force first N LEDs to black (useful for dummy/sacrificial LEDs)

### Timing Modes

- **11 Timing Modes**: AUTO, AUTO_LEGACY, SLOW_5-20%, FAST_5-25%
- **RP2350/RP2040 Compatible**: AUTO_LEGACY mode for WS2812C/D onboard LEDs (adapts to any CPU frequency)
- **Runtime Adjustable**: Change timing without restart via console or API
- **Overclock Safe**: Automatic CPU frequency detection (125-300+ MHz)
- **Console Commands**: Inspect and modify timing with `neo phys timing`
- **Bitrate Range**: 640 kHz (SLOW_20PCT) to 1000 kHz (FAST_25PCT)

### GPIO Optimizations

- **12mA Drive Strength**: 3x stronger than default (4mA) for long cables
- **FAST Slew Rate**: Sharp clock edges, reduced distortion >5 MHz
- **Glitch Prevention**: Pins set LOW before PIO init to eliminate startup flicker
- **SPI Optimized**: Tested stable at 3-20 MHz over 5m cables
- **Serial Optimized**: WS2812B timing precision (+-150ns tolerance)
- **CPU Frequency Adaptive**: Auto-adjusts clkdiv for 125-300 MHz operation

### Hardware Brightness (SPI LEDs)

- **Global Hardware Brightness**: APA102/SK9822 support 5-bit hardware brightness (0-31)
- **API Control**: `setHardwareBrightness(value)` for global brightness without color depth loss
- **Safe Ranges**: Clone chips require 16-30 range (below 16 flickers, 31 breaks sync)
- **Console Commands**: `neo phys config <index> hwbrightness <value>`
- **No Per-Pixel Brightness**: `setPixel(r,g,b,w)` on SPI returns false (no RGBW support)
- **Consistent API**: Matches Serial behavior (global brightness only)

### OpenKNX Integration

- **ETS Programming Safety**: `processBeforeRestart()` callback turns off all LEDs before ETS programming
- **Module Lifecycle**: Clean initialization and shutdown hooks
- **KNX Bus Ready**: Prepares for GroupObject integration (planned)

### Power Management (Enhanced)

- **Global Power Management**: GLOBAL (total budget), PER_CHANNEL (per output), PER_LED (per individual LED)
- **Per-Strip Power Limit Override**: Each physical strip can override global settings with 4 modes:
  - Mode 0: **Disabled** - No power limiting for this strip
  - Mode 1: **Use Global** - Inherit global power management settings (default)
  - Mode 2: **Custom (Fixed Value)** - Strip-specific fixed mA limit
  - Mode 3: **Custom (Per LED)** - Strip-specific mA/LED with automatic calculation
- **Soft-Limiting (ABL)**: Threshold-based gradual dimming instead of hard cutoff
- **Auto Brightness Cap**: Maximum brightness limit independent of power consumption
- **Slew Rate Control**: Smooth brightness transitions during power limiting
- **5-Channel RGBCCT Profiles**: WS2805, SK6812_RGBCCT, WS2814_RGBCCT current profiles
- **Requested vs. Actual Power**: Track both before and after limiting
- **Real-Time Monitoring**: Current consumption tracking via console or API

### Human Centric Lighting (HCL)

- **Dynamic Color Temperature**: Automatically adjusts warm/cool white balance throughout the day
- **Multiple HCL Modes**: Global, Per-Segment, or Disabled - flexible configuration
- **Two Curve Types**:
  - **Fixed Time**: Define start/end times with color temperature range (2700K-6500K)
  - **Sun Position**: Follows sunrise/sunset with configurable offsets
- **Smooth Transitions**: Slew rate control prevents abrupt color changes
- **RGBCCT Support**: Works with 5-channel LEDs (RGB + Warm White + Cool White)
- **Segment-Level Control**: Each segment can have independent HCL settings or share global
- **Real-Time Kelvin Control**: Manual override via KO (Communication Object)

### Effect System

- **Parameter Introspection API**: Effects describe their own parameters
- **Auto-Generated UI**: Console and web UI generate automatically
- **5-Channel RGBCCT Support**: Effects support RGB + Warm White + Cool White LEDs
- **12 Parameter Types**: UINT8, BOOL, COLOR_RGB, PERCENT, ENUM, etc.
- **Zero Code Changes**: Add new effects without modifying Segment/Console/UI
- **Type-Safe**: ParameterType enum for validation

### 2D / 3D Matrix Geometry

- **Topology-Aware Mapping**: Declare any `Segment` as a 2D (`width×height`) or 3D (`width×height×depth`) matrix via `setGeometry()`
- **8 Wiring Topologies**: Serpentine/linear rows & columns, 3D volumes, and tiled panel chains
- **Coordinate API**: `setPixelXY(x, y)` / `setPixelXYZ(x, y, z)` with automatic index mapping
- **Automatic Effect Routing**: `update2D()` / `update3D()` dispatch; 1D effects fall back gracefully line-by-line
- **Built-in 2D Effects**: ScrollText (5×7 font), Clock 2D, Snake 2D, Matrix 2D, Tetris 2D, TRON, Starfield Warp, Plasma Nebula, UFO Swarm, Game of Life 2D, DNA 2D, Aurora 2D, Lissajous 2D, Metaballs 2D — plus geometry-aware Fire, Noise & Cylon (render in 1D *or* 2D)

### Effektmanager (Cue Sequencer)

- **16 Effektmanager Instances**: Each a timed sequence of up to 10 effect cues, stored in KNX flash via ETS
- **Self-Contained Cues**: Every cue carries effect ID, up to 10 parameters, primary colour, brightness, duration, fade and text
- **Per-Segment Playback**: Any segment can run any EM via KO; automatic cue advance with configurable fade transitions
- **Chaining & Loop**: An EM can loop or chain into a follow-up EM for endless show sequences
- **Power-Off Restore**: Active EM/cue state is persisted and restored after reboot
- **Console & KO Control**: Start/stop/trigger cues live via `neo em` / `neo cue` or KNX group objects

### Effektkette (Distributed Rendering)

- **Virtual LED Band Across Devices**: Multiple KNX devices render one continuous effect — no pixel streaming over the bus
- **Master/Slave Sync**: Master sends a compact 6-byte sync telegram; slaves render their local window at the correct phase offset
- **Transparent To Effects**: `getLength()` reports the full virtual length, so effects compute in the full space with zero code changes
- **Watchdog Safety**: Slaves fall back to off after a configurable sync timeout

### Segment Transformations

- **Grouping**: Multiple physical LEDs display the same color as one logical pixel
- **Spacing**: Skip LEDs between groups (turn them off) for sparse patterns
- **Reverse Direction**: Run effects backwards without modifying effect code
- **Mirror Effect**: Mirror animations from the center outward for symmetrical displays
- **Offset**: Shift effect start position with wrap-around for rotating effects
- **Virtual Length**: Effects see reduced pixel count with grouping/spacing enabled

### Hardware Layer

- Multiple strip support (up to 7 on RP2040, 11 on RP2350, 7 on ESP32-S3)
- Protocol support: WS2812, WS2812B, WS2813, WS2815, WS2811, SK6812, SK6812_RGBCCT, WS2814, WS2814_RGBCCT, WS2805_RGBCCT, APA102, SK9822, WS2801
- Automatic driver selection based on platform and protocol
- DMA transfers for zero-CPU overhead (RP2040/RP2350)
- RMT hardware acceleration (ESP32-S3)
- SPI support for APA102/WS2801 strips

### Software Layer

- Virtual strip abstraction with automatic offset calculation
- Segment-based effect system
- 33 integrated effects (1D + 2D): Solid, Wipe, Rainbow, Pride2015, Juggle, BPM, Cylon, Fire, … (full list via `neo effects`)
- Per-segment brightness control
- Color order abstraction (RGB, GRB, BGR, RGBW, GRBW, RGBCCT, GRBCCT, RGBCTW, GRBCTW)
- Performance tracking and statistics

### Integration

- OpenKNX module interface
- Console command system for configuration and testing
- GroupObject support (planned)
- Real-time performance monitoring

---

## Quick Start

### Basic Example

```cpp
#include "OpenKNX.h"
#include "NeoPixel.h"

void setup() {
    openknx.init(0);
    openknx.addModule(13, neoPixelModule);
    openknx.setup();
    
    NeoPixelManager* neopixel_manager = neoPixelModule.getManager();
    if(neopixel_manager)
    {
      // Create a physical strip (GPIO 9, 64 LEDs, WS2812B, RGB)
      auto strip = neopixel_manager->addStrip(22, 64, LedProtocol::WS2812B, ColorOrder::RGB);
      // Initialize the physical strip
      strip->init(); 
    
      // Update the strip
      neopixel_manager->updateAll();
    }
}

void loop() {
    openknx.loop();
}
```

### Multi-Strip Example with Effects

```cpp
void setup() {
    openknx.init(0);
    openknx.addModule(13, neoPixelModule);
    openknx.setup();
    

    NeoPixelManager* npxmgr = neoPixelModule.getManager();
    if(npxmgr)
    {

      // Add three physical strips (Default Order is RGB)
      auto strip0 = npxmgr->addStrip(22, 64, LedProtocol::WS2812B, ColorOrder::RGB);
      auto strip1 = npxmgr->addStrip(7, 64, LedProtocol::WS2812B, ColorOrder::RGB);
      auto strip2 = npxmgr->addSpiStrip(9, 8, 40, LedProtocol::APA102, ColorOrder::RGB);

      // Initialize the physical strips
      if(strip0) strip0->init();
      if(strip1) strip1->init();
      if(strip2) strip2->init();
      
      // ONE VirtualStrip for all (168 LEDs total: 64+64+40)
      auto virt0 = npxmgr->addVirtualStrip(168, ColorOrder::RGB);  // Default RGB, PhysicalStrips handle conversion
      
      // Attach all physical strips
      npxmgr->attachPhysicalToVirtual(virt0, strip0, 0);   // Offset 0-63
      npxmgr->attachPhysicalToVirtual(virt0, strip1, 64);  // Offset 64-127
      npxmgr->attachPhysicalToVirtual(virt0, strip2, 128); // Offset 128-167

      // ONE segment for all LEDs
      Segment* seg0 = npxmgr->addSegment(virt0, 0, 167);  // All 168 LEDs

      // Set the getSolid effect to the segment0
      seg0->setEffect(EffectPool::getSolid());
      seg0->setPrimaryColor(50, 0, 0, 255); // Dark red
    
      // Enable auto-update
      npxmgr->updateAll();
}
```

### Console Configuration Example

```bash
# Add physical strips
neo phys add 9 8        # GPIO 9: 8 LEDs
neo phys add 22 64      # GPIO 22: 64 LEDs

# Create virtual strip
neo virt add 72         # 72 LEDs total

# Attach physical strips to virtual
neo virt attach 0 0     # Attach PhysStrip[0] to VirtStrip[0] at offset 0
neo virt attach 0 1     # Attach PhysStrip[1] to VirtStrip[0] at offset 8

# Create segments (effect zones)
neo seg add 0 0 35      # Segment[0]: LEDs 0-35 in VirtStrip[0]
neo seg add 0 36 71     # Segment[1]: LEDs 36-71 in VirtStrip[0]

# Assign effects
neo effect 0 1          # Rainbow on Segment[0]
neo effect 1 6          # Cylon on Segment[1]
neo brightness 1 200    # 78% brightness

# Start rendering
neo auto on             # Auto-update at 20 FPS

# Check performance
neo perf                # Show CPU usage and frame rate
```

### Advanced Configuration Features

#### Gamma Correction

Gamma correction improves color accuracy and perceived brightness linearity. Applies inverse gamma curve to compensate for human eye perception.

**Configuration via API:**
```cpp
// Enable gamma correction on a physical strip
auto strip = neopixel_manager->addStrip(22, 64, LedProtocol::WS2812B);
auto* cfg = strip->getConfig();
if (cfg) {
    cfg->setGammaCorrection(2.8f);  // Enable gamma correction (typical: 2.2-3.0)
    strip->applyConfig();            // Apply changes
}
```

**Console commands:**
```bash
# Show current gamma setting
neo phys config 0 gamma

# Set gamma correction to 2.8 (recommended)
neo phys config 0 gamma 2.8

# Disable gamma correction (linear, gamma = 1.0)
neo phys config 0 gamma 1.0
```

**Technical details:**
- **Formula**: `output = input^(1/gamma)` → brightens low values, perceptually linear
- **Lookup Table**: Pre-calculated 256-byte table at init (~0.25ms overhead, once)
- **Performance**: O(1) array access in hot path (~3 CPU cycles per color channel)
- **Recommended values**: 2.2 (sRGB), 2.8 (LED strips), 3.0 (dim environments)
- **Disable**: Set `gamma = 1.0` for linear/no correction

#### Skip First LEDs (Fast Path)

Force the first N LEDs to black - useful for dummy/sacrificial LEDs or signal regeneration.

**Configuration via API:**
```cpp
// Skip first 2 LEDs (force them to black)
auto* cfg = strip->getConfig();
if (cfg) {
    cfg->setSkipFirstLeds(2);       // First 2 LEDs always black
    strip->applyConfig();
}
```

**Console commands:**
```bash
# Skip first LED
neo phys config 0 skipfirst 1

# Skip first 3 LEDs
neo phys config 0 skipfirst 3

# Disable skip (default)
neo phys config 0 skipfirst 0
```

**Use cases:**
- **Dummy LEDs**: Some WS2812B strips use LED#0 as a signal regenerator
- **Data integrity**: Skip problematic first LED if signal quality is poor
- **Clock regeneration**: APA102 strips benefit from a dummy LED for timing
- **Cable runs**: First LED after long cable may have corrupt color

**Performance:** O(1) integer compare (~2 CPU cycles per LED)

#### Skip Mask (Flexible Path)

Skip arbitrary LEDs using an efficient bitset. Useful for complex LED arrangements or broken LEDs.

**Configuration via API:**
```cpp
auto* cfg = strip->getConfig();
if (cfg) {
    // Initialize skip mask for 64 LEDs
    cfg->initSkipMask(64);
    
    // Mark individual LEDs to skip
    cfg->setLedSkip(0, true);   // Skip LED#0
    cfg->setLedSkip(15, true);  // Skip LED#15
    cfg->setLedSkip(30, true);  // Skip LED#30
    
    strip->applyConfig();
}
```

**Console commands:**
```bash
# Initialize skip mask for current strip LED count
neo phys config 0 skipmask init

# Skip individual LEDs
neo phys config 0 skipmask set 0 1    # Skip LED#0
neo phys config 0 skipmask set 15 1   # Skip LED#15
neo phys config 0 skipmask set 30 1   # Skip LED#30

# Re-enable LED
neo phys config 0 skipmask set 15 0   # Enable LED#15

# List all skipped LEDs
neo phys config 0 skipmask list

# Clear skip mask (frees memory)
neo phys config 0 skipmask clear
```

**Use cases:**
- **Broken LEDs**: Skip individual defective LEDs
- **Complex patterns**: Create custom LED masks (e.g., checkerboard)
- **Physical wiring**: Skip LEDs used for other purposes
- **Matrix layouts**: Disable unused LEDs in irregular matrix shapes

**Performance:**
- O(1) bitset access (~3 CPU cycles per LED)
- Memory: ~1 bit per LED (300 LEDs = 38 bytes + 24 bytes std::vector overhead)
- Only allocated when `initSkipMask()` called (empty = no memory overhead)

---

## Architecture

### System Overview

```
┌─────────────────────────────────────────────────────────┐
│                    NeoPixel Module                      │
│              (OpenKNX Integration Layer)                │
│  - Console commands (with parameter API)                │
│  - GroupObject handling (planned)                       │
│  - Lifecycle management                                 │
└────────────────────────┬────────────────────────────────┘
                         |
┌────────────────────────▼────────────────────────────────┐
│                  NeoPixelManager                        │
│  - Physical strip lifecycle                             │
│  - Virtual strip composition                            │
│  - Segment orchestration                                │
│  - Effect update scheduling                             │
│  - GLOBAL Power Management (NEW!)                       │
│    └─> PowerManager: Current limiting across ALL strips │
└────┬────────────┬─────────────┬─────────────────────────┘
     |            |             |
┌────▼───────┐  ┌─▼────────┐  ┌─▼────────┐
│ Physical   │  │ Virtual  │  │ Segment  │
│ Strip      │  │ Strip    │  │ + State  │
│+ColorOrder │  │(RGB only)│  │ +Config  │
│+TimingMode │  │          │  │          │
└────┬───────┘  └──────────┘  └─────┬────┘
     |                              |
┌────▼───────────────┐        ┌─────▼─────────────────┐
│ IHardwareDriver    │        │  Effect (Pool)        │
│  - PIO (RP2040)    │        │  - State in segment   │
│    + 11 Timings    │        │  - Parameter API      │
│  - RMT (ESP32)     │        │  - Self-describing    │
│  - SPI (All)       │        │                       │
└────────────────────┘        └───────────────────────┘
```

**Effect System (NEW):**
```
┌──────────────────────────────────────────────────────┐
│          Effect Pool (one instance per type)         │
│  Solid │ Rainbow │ BPM │ Pride │ ... (33 effects)    │
└────┬─────────┬──────┬─────┬──────────────────────────┘
     │         │      │     │
     └─────────┴──────┴─────┴────► Shared by 100 segments
                                   = 8 bytes per effect
                                   vs 800+ bytes with state
```

### Data Flow with Global Power Management

```
┌──────────────────────────────────────────────────────────┐
│ PHASE 1: Effect Updates                                  │
│ Effect.update() -> Segment.setPixel() -> VirtualStrip    │
│ Calculates ideal pixel colors (RGB/RGBW/RGBCCT)          │
└───────────────────────┬──────────────────────────────────┘
                        ▼
┌──────────────────────────────────────────────────────────┐
│ PHASE 2: GLOBAL POWER MANAGEMENT                         │
│ NeoPixelManager::_applyPowerLimit() [PRIVATE HELPER]     │
│ ├─ Calculate total current across ALL VirtualStrips      │
│ ├─ PowerManager: Sum(I_strip1 + I_strip2 + ...)          │
│ ├─ If total > limit: globalScale = limit / total         │
│ └─ Scale ALL VirtualStrip buffers: pixel *= globalScale  │
└───────────────────────┬──────────────────────────────────┘
                        ▼
┌──────────────────────────────────────────────────────────┐
│ PHASE 3: Sync Virtual→Physical [PUBLIC: syncAll()]       │
│ VirtualStrip.syncToPhysical()                            │
│ Copy SCALED buffer to PhysicalStrips with ColorOrder     │
│ conversion (RGB→GRB/BGR/etc.) + Hardware brightness      │
└───────────────────────┬──────────────────────────────────┘
                        ▼
┌──────────────────────────────────────────────────────────┐
│ PHASE 4: Hardware Transfer [PUBLIC: showAll()]           │
│ PhysicalStrip.show() → DMA/PIO/RMT/SPI                   │
│ Non-blocking hardware transfer to GPIO                   │
└───────────────────────┬──────────────────────────────────┘
                        ▼
┌──────────────────────────────────────────────────────────┐
│ LED Hardware: Displays scaled, safe output               │
│ Power consumption ≤ configured limit                     │
└──────────────────────────────────────────────────────────┘

METHOD FLOW:
  update(deltaTime)      -> updateEffects(dt) -> updateAll() -> Override timing=0
  updateEffects(dt)      -> Segment effects only (Phase 1)
  updateAll()            -> applyPowerLimit() -> syncAll() -> showAll()
  
GRANULAR CONTROL (all 4 phases individually):
  mgr->updateEffects(dt);   // Phase 1: Calculate effects
  mgr->applyPowerLimit();   // Phase 2: Apply power scaling
  mgr->syncAll();           // Phase 3: Sync buffers
  mgr->showAll();           // Phase 4: Hardware transfer
```


### Memory Layout

```
System Components                RAM Usage
────────────────────────────────────────────
NeoPixelManager                  ~200 bytes
PhysicalStrip (per strip)        ~150 bytes + LED buffer
  ├─ LED buffer (RGB)            N × 3 bytes
  └─ DMA buffer (if enabled)     N × 4 bytes
VirtualStrip                     ~70 bytes + LED buffer
  └─ LED buffer                  N × bytesPerLed
Segment (per segment)            ~180 bytes
Effect instances (shared)        ~200 bytes total

Example: 3 strips (100+64+8 LEDs), 1 virtual (172 LEDs), 3 segments
Total RAM: ~3.2 KB
```

### ColorOrder Architecture

**Design Philosophy:** Unified RGB interface with per-strip hardware adaptation.

#### Overview

The ColorOrder system provides automatic color byte reordering for different LED hardware:

```
┌──────────────┐
│ Application  │  Always uses logical RGB(W) colors
│   (Effects)  │  Example: RED = RGB(255, 0, 0)
└──────┬───────┘
       │ Always RGB/RGBW/RGBCCT
       ▼
┌──────────────┐
│ VirtualStrip │  Stores pixels in RGB/RGBW/RGBCCT format
│   Buffer     │  [R, G, B] or [R, G, B, W]
└──────┬───────┘
       │ syncToPhysical() sends RGB
       ▼
┌──────────────┐
│PhysicalStrip │  Pass-through layer (NO conversion!)
│              │  Forwards RGB directly to driver
│ ColorOrder:  │  Stored but not used for conversion
│   GRB / BGR  │  Driver reads it via getColorOrder()
└──────┬───────┘
       │ RGB unchanged
       ▼
┌──────────────┐
│ Hardware     │  rgbToBuffer(): RGB → ColorOrder
│ Driver (PIO/ │  Example GRB: RGB(255,0,0) → [0,255,0]
│  RMT / SPI)  │  Example BGR: RGB(255,0,0) → [0,0,255]
│              │  WS2812B sends: [G, R, B]
│              │  APA102 sends: [Brightness, B, G, R]
└──────────────┘
```

#### Supported ColorOrders

**RGB Protocols (3-byte):**

| ColorOrder | LED Chips          | Byte Mapping       | Example (RED)      |
|------------|-------------------|--------------------|--------------------|
| `NONE`     | Auto-detect        | Uses protocol default | Protocol-specific |
| `RGB`      | WS2811, SK9822 clones | [R, G, B]       | [255, 0, 0]        |
| `RBG`      | Rare variants      | [R, B, G]          | [255, 0, 0]        |
| `GRB`      | WS2812B, SK6812   | [G, R, B]          | [0, 255, 0]        |
| `GBR`      | Rare variants      | [G, B, R]          | [0, 0, 255]        |
| `BRG`      | Rare variants      | [B, R, G]          | [0, 255, 0]        |
| `BGR`      | APA102 (some clones) | [B, G, R]        | [0, 0, 255]        |

**RGBW Protocols (4-byte):**

| ColorOrder | LED Chips          | Byte Mapping       | Example (RED)      |
|------------|-------------------|--------------------|--------------------|
| `RGBW`     | SK6812-RGBW variants | [R, G, B, W]     | [255, 0, 0, 0]     |
| `RBGW`     | Rare variants      | [R, B, G, W]       | [255, 0, 0, 0]     |
| `GRBW`     | SK6812-RGBW (common) | [G, R, B, W]     | [0, 255, 0, 0]     |
| `GBRW`     | Rare variants      | [G, B, R, W]       | [0, 0, 255, 0]     |
| `BRGW`     | Rare variants      | [B, R, G, W]       | [0, 255, 0, 0]     |
| `BGRW`     | Rare variants      | [B, G, R, W]       | [0, 0, 255, 0]     |

**RGBCCT Protocols (5-byte):**

| ColorOrder | LED Chips          | Byte Mapping       | Example (RED)          |
|------------|-------------------|--------------------|------------------------|
| `RGBCCT`   | RGBCCT variants   | [R, G, B, WW, CW]  | [255, 0, 0, 0, 0]      |
| `GRBCCT`   | RGBCCT variants   | [G, R, B, WW, CW]  | [0, 255, 0, 0, 0]      |
| `RGBCTW`   | RGBCCT variants   | [R, G, B, CW, WW]  | [255, 0, 0, 0, 0]      |
| `GRBCTW`   | RGBCCT variants   | [G, R, B, CW, WW]  | [0, 255, 0, 0, 0]      |

**Total:** All 17 possible color byte orders (1 auto + 6 RGB + 6 RGBW + 4 RGBCCT)

#### Data Flow Example

**Scenario:** WS2812B (GRB hardware) showing RED

```
1. Application:      segment->setPrimaryColor(255, 0, 0, 0);  // Logical RGB

2. Effect:           Reads config.primaryRGBW = 0xFF000000
                     Calls segment->setPixel(i, 255, 0, 0, 0);

3. Segment:          Applies brightness
                     Calls virtualStrip->setPixel(idx, 255, 0, 0);

4. VirtualStrip:     Stores in buffer: [255, 0, 0]  (Always RGB!)
                     Calls syncToPhysical()

5. PhysicalStrip:    Passes RGB directly: setPixel(i, 255, 0, 0)
                     Calls driver->setPixel(i, 255, 0, 0);

6. Driver:           Reads ColorOrder = GRB
                     rgbToBuffer(): RGB(255,0,0) → buffer[0]=0, buffer[1]=255, buffer[2]=0
                     Writes bytes: [0, 255, 0]

7. WS2812B LED:      Interprets as: G=0, R=255, B=0 → RED
```

#### Key Design Principles

1. **VirtualStrip is ColorOrder-agnostic**
   - Always stores RGB/RGBW/RGBCCT internally
   - No color conversion in VirtualStrip layer
   - Simplifies effect development

2. **PhysicalStrip is a pass-through layer**
   - Forwards RGB values directly to driver
   - Stores ColorOrder setting but doesn't use it
   - Passes ColorOrder to driver via setColorOrder()

3. **Hardware drivers handle ColorOrder conversion**
   - rgbToBuffer() does the ONLY ColorOrder mapping
   - Each driver (PIO/RMT/SPI) implements the same logic
   - sendData/show functions are ColorOrder-agnostic (1:1 byte transfer)

4. **No double-mapping**
   - ColorOrder conversion happens ONCE (in driver's rgbToBuffer)
   - All other layers pass RGB unchanged
   - Clean separation of concerns

#### Mixed ColorOrders in ONE VirtualStrip

**This is the killer feature:** Combine strips with different ColorOrders seamlessly!

```cpp
// Example: WS2812B (GRB) + SK9822 (RGB) in one logical strip
auto strip0 = mgr->addStrip(22, 64, LedProtocol::WS2812B);  // Auto: GRB
auto strip1 = mgr->addSpiStrip(9, 8, 40, LedProtocol::SK9822);  // Auto: RGB

// Combine into ONE VirtualStrip
auto virt = mgr->addVirtualStrip(104);  // Always RGB internally!
mgr->attachPhysicalToVirtual(virt, strip0, 0);    // WS2812B at 0-63 (GRB)
mgr->attachPhysicalToVirtual(virt, strip1, 64);   // SK9822 at 64-103 (RGB)

// ONE segment, ONE effect across BOTH strips with DIFFERENT hardware!
auto seg = mgr->addSegment(virt, 0, 103);
seg->setEffect(EffectPool::getRainbow());
seg->setPrimaryColor(255, 0, 0, 255);  // RED on both strips
```

**Result:** Both strips show the same logical colors despite different hardware!

#### Setting ColorOrder

**Auto-Detect (Recommended):**

```cpp
// ColorOrder is automatically set based on protocol
auto strip1 = mgr->addStrip(pin, count, LedProtocol::WS2812B);  // Auto: GRB
auto strip2 = mgr->addSpiStrip(mosi, sck, count, LedProtocol::SK9822);  // Auto: RGB
```

**Explicit Override (for clones/variants):**

```cpp
// 1-Wire strips
auto strip = mgr->addStrip(pin, count, protocol, ColorOrder::RGB);  // Override

// SPI strips
auto strip = mgr->addSpiStrip(mosi, sck, count, protocol, ColorOrder::BGR);

// Console
neo phys add 9 64 2 1      # GPIO 9, 64 LEDs, WS2812B, ColorOrder=GRB
neo spi add 8 9 40 5 4     # MOSI=8, SCK=9, 40 LEDs, APA102, ColorOrder=BGR
```

**VirtualStrip ColorOrder (Legacy/Ignored):**

VirtualStrip has a ColorOrder parameter for backward compatibility, but it's **not used** for color conversion. VirtualStrip always stores RGB/RGBW/RGBCCT internally.

```cpp
// This parameter is ignored for color conversion
auto virt = mgr->addVirtualStrip(100, ColorOrder::RGB);  // Always RGB internally
```

#### Troubleshooting ColorOrder

**Problem:** Wrong colors (e.g., RED shows as GREEN)

**Solution:**

1. **Check hardware datasheet** - Verify actual ColorOrder
   - WS2812B: Usually GRB (but some clones are RGB!)
   - APA102: Usually BGR
   - SK6812: Usually GRB or GRBW

2. **Test all combinations:**
   ```cpp
   // Try each ColorOrder until colors match
   ColorOrder::RGB   // If this works, your LEDs are RGB-native
   ColorOrder::GRB   // Most WS2812B
   ColorOrder::BGR   // Most APA102
   ```

3. **Console test:**
   ```bash
   neo color 0 50 0 0   # Should show RED
   neo color 0 0 50 0   # Should show GREEN
   neo color 0 0 0 50   # Should show BLUE
   ```

**Example:** Your hardware tested as RGB-native (unusual but valid):

```cpp
auto strip0 = mgr->addStrip(22, 64, LedProtocol::WS2812B, ColorOrder::RGB);
auto strip2 = mgr->addSpiStrip(9, 8, 40, LedProtocol::APA102, ColorOrder::RGB);
```

#### Performance Impact

ColorOrder conversion has **negligible** performance impact:

- **When:** Once per frame during `syncToPhysical()`
- **Where:** Simple switch-case byte reordering
- **Cost:** ~3 CPU cycles per LED (~0.01ms for 100 LEDs)
- **DMA/PIO:** Still zero-CPU overhead during GPIO transmission

```
Benchmark (100 LEDs, RP2040 @ 133MHz):
- No ColorOrder:      0.08ms
- With ColorOrder:    0.09ms  (+0.01ms)
- DMA transfer:       0.00ms  (zero CPU)
```

---

## Installation

### PlatformIO

Add to `platformio.ini`:

```ini
[env:your_board]
lib_deps =
    https://github.com/OpenKNX/OFM-NeoPixel.git

build_flags =
    -DNEOPIXEL_MODULE
    ; Optional: Configure resource limits
    ; -DNEOPIXEL_MAX_PHYSICAL_STRIPS=12
    ; -DNEOPIXEL_MAX_VIRTUAL_STRIPS=6
    ; -DNEOPIXEL_MAX_SEGMENTS=32
    ; -DNEOPIXEL_ENFORCE_LIMITS=1
```

**Resource Limits:**

The library includes configurable limits to prevent memory exhaustion:

- `NEOPIXEL_MAX_PHYSICAL_STRIPS` (default: 8) - Maximum physical LED strips
- `NEOPIXEL_MAX_VIRTUAL_STRIPS` (default: 12) - Maximum virtual strips
- `NEOPIXEL_MAX_SEGMENTS` (default: 16) - Maximum segments
- `NEOPIXEL_ENFORCE_LIMITS` (default: 1) - Enable/disable limit enforcement

These limits are used for vector pre-allocation and optional runtime enforcement.

### Arduino IDE

1. Download the repository as ZIP
2. Sketch -> Include Library -> Add .ZIP Library
3. Select the downloaded ZIP file

### OpenKNX Project

1. Clone into your OpenKNX project's `lib` directory:
```bash
cd lib
git clone https://github.com/OpenKNX/OFM-NeoPixel.git
```

2. Add to your `main.cpp`:
```cpp
#ifdef NEOPIXEL_MODULE
    #include "NeoPixel.h"
#endif

void setup() {
    // ...
    #ifdef NEOPIXEL_MODULE
        openknx.addModule(13, neoPixelModule);
    #endif
    // ...
}
```

3. Define in `platformio.ini`:
```ini
build_flags =
    -DNEOPIXEL_MODULE
    ; Optional: Enable tests, benchmarks, and debug output
    ; -DOPENKNX_NEOPIXEL_TESTS
    ; -DOPENKNX_NEOPIXEL_BENCHMARK
    ; -DOPENKNX_NEOPIXEL_TRACE1
```

---

## Hardware Support

### Supported Microcontrollers

| Platform | Architecture | PIO/RMT Channels | Max Strips | Status |
|----------|--------------|------------------|------------|--------|
| RP2040   | ARM Cortex-M0+ | 8 PIO (7 usable) | 7 + 2 SPI | Tested |
| RP2350   | ARM Cortex-M33 | 12 PIO (11 usable) | 11 + 2 SPI | Tested |
| ESP32-S3 | Xtensa LX7 | 4 RMT (3 usable) | 7 + 2 SPI | Not Tested |

### Supported LED Protocols

#### 1-Wire Protocols (Single Data Line)

| Protocol | Voltage | Colors | Speed | Color Order | Notes |
|----------|---------|--------|-------|-------------|-------|
| WS2812   | 5V      | RGB    | 800kHz | GRB | Original |
| WS2812B  | 5V      | RGB    | 800kHz | GRB | Most common |
| WS2813   | 5V      | RGB    | 800kHz | GRB | Data backup line |
| WS2815   | 12V     | RGB    | 800kHz | GRB | High voltage |
| WS2811   | 12V     | RGB    | 400kHz | RGB | Slower timing |
| SK6812   | 5V/12V  | RGBW   | 800kHz | GRBW | 4-channel |
| SK6812_RGBCCT | 5V/12V  | RGBCCT | 800kHz | RGBCCT/GRBCCT/RGBCTW/GRBCTW | 5-channel (RGB+WW+CW) |
| SK6805   | 5V      | RGBW   | 800kHz | GRBW | 4-channel |
| WS2814   | 12V     | RGBW   | 800kHz | GRBW | 4-channel |
| WS2814_RGBCCT | 12V     | RGBCCT | 800kHz | RGBCCT/GRBCCT/RGBCTW/GRBCTW | 5-channel (RGB+WW+CW) |
| WS2805_RGBCCT | 12V/24V     | RGBCCT | 800kHz | GRBCCT | 5-channel (RGB+WW+CW) |
| TM1814   | 12V     | RGBW   | 800kHz | GRBW | 4-channel |
| GS8208   | 12V     | RGB    | 800kHz | GRB | High voltage |

#### SPI Protocols (Clock + Data Lines)

| Protocol | Voltage | Colors | Max Speed | Features |
|----------|---------|--------|-----------|----------|
| APA102   | 5V      | RGB + Brightness | 20 MHz | Per-LED brightness |
| SK9822   | 5V      | RGB + Brightness | 15 MHz | APA102 clone |
| WS2801   | 5V      | RGB    | 25 MHz | Simple SPI |
| LPD8806  | 5V      | RGB (7-bit) | 20 MHz | Legacy |

### Wiring

#### 1-Wire (WS2812B, SK6812, etc.)

```
RP2040/ESP32         LED Strip
─────────────────────────────
GPIO Pin    ────────► DIN
GND         ────────► GND
5V/12V      ────────► VCC
```

**Important:** A 3.3V-to-5V **level shifter is highly recommended** for reliable operation. While some setups work without it (especially with short wires <30cm), LED strips expect 5V logic levels. The RP2040/RP2350/ESP32 output 3.3V, which may cause:
- Random flickering or glitches
- First LED showing wrong colors
- Unreliable data transmission with longer strips

#### SPI (APA102, WS2801)

```
RP2040/ESP32         LED Strip
─────────────────────────────
SPI MOSI    ────────► DI/SDI
SPI SCK     ────────► CI/CLK
GND         ────────► GND
5V          ────────► VCC
```

**Important:** A 3.3V-to-5V **level shifter is highly recommended** for both MOSI and SCK lines. APA102/WS2801 strips expect 5V logic levels for reliable high-speed SPI communication.

### Power Considerations

- **Current Draw:**
  - WS2812B: ~60mA per LED at full white
  - SK6812 RGBW: ~80mA per LED at full white
  - RGBCCT (RGB+WW+CW): depends on profile (two white channels)
  - APA102: ~60mA per LED at full brightness
  
- **Power Supply:**
  - Use external 5V power supply for >10 LEDs
  - Calculate total current: (LED count × 60mA) + 20% safety margin
  - Example: 100 LEDs × 60mA = 6A minimum power supply
  
- **Wiring Best Practices:**
  - Add 1000µF capacitor between VCC and GND near LED strip
  - Use 470Ω resistor on data line for signal protection
  - Keep data wire short (<30cm) or use level shifter
  - Use proper wire gauge for power (18-22 AWG for <3A, 16 AWG for >3A)
  
- **Level Shifter:**
  - **Highly recommended** for 3.3V microcontrollers (RP2040/RP2350/ESP32)
  - Prevents flickering, glitches, and unreliable operation
  - Required for long cable runs (>30cm)
  - See wiring section above for recommended ICs and tutorials

### Timing Modes

Fine-grained bitrate control for compatibility with different LED chips and RP2350/RP2040 timings.

#### Overview

LED strips like WS2812B expect data at **800 kHz** (±5% tolerance). The library calculates PIO clock dividers based on the CPU frequency:

```
PIO Clock Divider = CPU Frequency / (Target Frequency × 10 cycles/bit)
```

| Platform | CPU Frequency | Default Divider | Bitrate |
|----------|--------------|----------------|---------|
| RP2040   | 125 MHz      | 15.625         | 800 kHz |
| RP2350   | 150 MHz      | 18.750         | 800 kHz |

#### Why Timing Modes?

Some scenarios require non-standard timing:

1. **RP2350/RP2040 Onboard LEDs** (XIAO RP2350/RP2040): Newer WS2812C/D chips prefer 960 kHz (AUTO_LEGACY)
2. **Overclocked Systems**: AUTO_LEGACY automatically adapts from 125 MHz to 300+ MHz
3. **Timing-Sensitive Chips**: Some clones need slower/faster bitrates
4. **Cable Length**: Long wires may need slower speeds for reliability

#### Available Modes

| Mode | Bitrate | Multiplier | Use Case |
|------|---------|------------|----------|
| `AUTO` | 800 kHz | 1.0× | **Default** - WS2812B specification |
| `AUTO_LEGACY` | 960 kHz* | Adaptive | **WS2812C/D onboard LEDs** - adapts to CPU freq |
| `SLOW_20PCT` | 640 kHz | 0.80× | Long cables, timing-sensitive chips |
| `SLOW_15PCT` | 680 kHz | 0.85× | Moderate slowdown |
| `SLOW_10PCT` | 720 kHz | 0.90× | Minor adjustment |
| `SLOW_5PCT` | 760 kHz | 0.95× | Fine-tuning |
| `FAST_5PCT` | 840 kHz | 1.05× | Faster refresh |
| `FAST_10PCT` | 880 kHz | 1.10× | Above spec |
| `FAST_15PCT` | 920 kHz | 1.15× | High-speed strips |
| `FAST_20PCT` | 960 kHz | 1.20× | Maximum speed |
| `FAST_25PCT` | 1000 kHz | 1.25× | Extreme (may cause glitches) |

\* AUTO_LEGACY targets 960 kHz at any CPU frequency (125-300 MHz tested)
  - 125 MHz: clkdiv=13.02 → 960 kHz
  - 150 MHz: clkdiv=15.63 → 960 kHz
  - 200 MHz: clkdiv=20.83 → 960 kHz
  - 300 MHz: clkdiv=31.25 → 960 kHz

#### API Usage

**Creating Strips with Timing Modes:**

```cpp
// Auto mode (default) - 800 kHz for WS2812B
auto strip0 = npxmgr->addStrip(22, 64, LedProtocol::WS2812B, ColorOrder::RGB);

// AUTO_LEGACY mode for WS2812C/D onboard LED - 960 kHz (adapts to CPU freq)
auto strip1 = npxmgr->addStrip(12, 1, LedProtocol::WS2812B, ColorOrder::RGB, 
                               TimingMode::AUTO_LEGACY);

// Slow mode for long cables
auto strip2 = npxmgr->addStrip(9, 100, LedProtocol::WS2812B, ColorOrder::RGB, 
                               TimingMode::SLOW_10PCT);
```

**Runtime Timing Changes:**

```cpp
// Get current timing mode
TimingMode mode = strip->getTimingMode();

// Change timing mode (recreates driver, waits for DMA completion)
strip->setTimingMode(TimingMode::FAST_5PCT);
```

#### Console Commands

**List all timing modes:**
```bash
neo phys timings
# Output:
# Available Timing Modes:
# ┌────┬────────────────┬──────────┬────────────┐
# │ ID │ Mode           │ Bitrate  │ Multiplier │
# ├────┼────────────────┼──────────┼────────────┤
# │ 0  │ AUTO           │ 800 kHz  │ 1.00×      │
# │ 1  │ LEGACY_125MHZ  │ 800 kHz* │ Fixed      │
# │ 2  │ SLOW_20PCT     │ 640 kHz  │ 0.80×      │
# ...
```

**Show current timing for a strip:**
```bash
neo phys timing 0
# Output:
# PhysicalStrip[0] Timing Mode: LEGACY_125MHZ
#   System Clock: 150000000 Hz (150.00 MHz)
#   Target Frequency: 800000 Hz (800 kHz)
```

**Change timing mode:**
```bash
neo phys timing 0 fast10        # Set to FAST_10PCT
neo phys timing 1 auto          # Set to AUTO
neo phys timing 2 slow_20pct    # Set to SLOW_20PCT (flexible parsing)
```

**Show detailed timing information:**
```bash
neo phys timing 0 info
# Output:
# PhysicalStrip[0] - Detailed Timing Information
# ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
# System Information:
#   CPU Frequency: 150000000 Hz (150.00 MHz)
#   Platform: RP2350
# 
# Strip Configuration:
#   GPIO: 12
#   LED Count: 1
#   Protocol: WS2812B
#   ColorOrder: RGB
# 
# Timing Configuration:
#   Mode: LEGACY_125MHZ
#   Target Frequency: 800000 Hz (800 kHz)
# 
# PIO Details:
#   PIO Instance: 0
#   State Machine: 0
#   Clock Divider: 15.62
#   Actual Bitrate: 800000 Hz (800 kHz)
#   Deviation: 0.00%
```

#### Timing Mode Parsing

The console accepts flexible input formats:
- Uppercase: `AUTO`, `LEGACY_125MHZ`, `SLOW_10PCT`
- Lowercase: `auto`, `legacy`, `slow10`, `fast25`
- With/without underscore: `fast_20pct`, `fast20`
- Short forms: `legacy`, `slow5`, `fast10`

#### Implementation Notes

- **Overclock Safe**: Automatically detects CPU frequency via `clock_get_hz(clk_sys)`
- **Works at any frequency**: 125, 150, 200, 300 MHz tested
- **Driver Recreation**: Changing timing mode recreates the PIO driver
  - Waits for DMA transfer completion
  - Clears LED buffer for clean state
  - Reassigns PIO/SM/DMA resources
- **No Effect on VirtualStrip**: Timing is per-PhysicalStrip only

#### Troubleshooting Timing Issues

| Symptom | Possible Cause | Solution |
|---------|---------------|----------|
| First LED flickers | Wrong timing, no level shifter | Try `SLOW_10PCT`, add level shifter |
| Random colors | Timing too fast | Use `SLOW_5PCT` or `SLOW_10PCT` |
| RP2350 onboard LED not working | WS2812C needs faster timing | Use `AUTO_LEGACY` (960 kHz) |
| Works on RP2040, fails on RP2350 | Different LED chip generation | Try `AUTO_LEGACY` or `FAST_15PCT` |
| All LEDs off | Timing too slow | Try `FAST_5PCT` or check wiring |

---

## Console Commands

### Overview

All commands start with `neo` prefix. Use `neo help` to see available commands.

### Core Commands

#### Information

```bash
neo                     # Show module info and strip count
neo list                # List all strips, virtual strips, and segments
neo info                # Detailed system information
neo perf                # Performance statistics (render time, measured tick interval/rate, histogram)
neo perf reset          # Reset performance statistics, start a new measurement window
```

#### Update Control

```bash
neo update              # Manual update (send buffer to LEDs)
neo clear               # Clear all LEDs (turn off)
neo speed <ms>          # Set update interval (e.g., 'neo speed 50' = 20 FPS)
neo auto <on|off>       # Enable/disable auto-update mode
```

**Update Speed Presets:**

```bash
neo speed slow          # 10 FPS (100ms)
neo speed normal        # 20 FPS (50ms) - default
neo speed fast          # 30 FPS (33ms)
neo speed max           # 50 FPS (20ms)
neo speed extreme       # 80 FPS (12ms)
neo speed ludicrous     # 120 FPS (4ms)
```

### Physical Strip Commands

```bash
neo phys add <pin> <count> [protocol]
    # Add physical strip
    # Examples:
    neo phys add 9 64              # GPIO 9, 64 LEDs, WS2812B (default)
    neo phys add 22 100 SK6812     # GPIO 22, 100 LEDs, SK6812 RGBW
    neo phys add 22 100 SK6812_RGBCCT  # GPIO 22, 100 LEDs, SK6812 RGBCCT (5-channel)
    neo phys add 5 50 APA102       # GPIO 5, 50 LEDs, APA102 (SPI)

neo phys del <index>
    # Delete physical strip by index
    neo phys del 0

neo phys list
    # List all physical strips with details

neo phys timings
    # List all available timing modes
    # Shows: ID, Mode name, Bitrate, Multiplier

neo phys timing <index>
    # Show current timing mode for a physical strip
    # Example:
    neo phys timing 0              # Show timing for strip 0

neo phys timing <index> <mode>
    # Set timing mode for a physical strip
    # Recreates driver with new timing (waits for DMA completion)
    # Examples:
    neo phys timing 0 auto         # Default 800 kHz
    neo phys timing 1 legacy       # AUTO_LEGACY mode (960 kHz)
    neo phys timing 0 slow10       # 10% slower (720 kHz)
    neo phys timing 2 fast_25pct   # 25% faster (1000 kHz)

neo phys timing <index> info
    # Show detailed timing information
    # Includes: CPU frequency, PIO details, clock divider, actual bitrate
    # Example:
    neo phys timing 0 info
```

### Physical Strip Config Commands

```bash
neo phys config <index> info
    # Show complete config for physical strip
    # Displays: Protocol, timing, brightness, hardware brightness, GPIO pins,
    #           PIO/SM allocation, DMA channel, frequency + clkdiv
    # Example output:
    #   Type: SPI Strip (APA102/SK9822)
    #   Pins: CLK=GPIO2, MOSI=GPIO4
    #   Hardware: PIO0/SM0 (SPI), DMA Ch7
    #   SPI Frequency: 3 MHz (clkdiv: 50.00)
    #   HW Brightness: 18 (range: 0-31, default: 16)
    neo phys config 0 info

neo phys config <index> brightness [value]
    # Get/Set software brightness (0-255)
    neo phys config 0 brightness        # Show current value
    neo phys config 0 brightness 128    # Set to 50%

neo phys config <index> hwbrightness [value]
    # Get/Set hardware brightness (driver-specific range)
    # APA102/SK9822: 0-31 (safe range: 16-30)
    # WS2812B: 0-255 (not used, software only)
    neo phys config 0 hwbrightness      # Show current + limits
    neo phys config 0 hwbrightness 20   # Set to 20/31

neo phys config <index> frequency [hz]
    # Get/Set SPI frequency (SPI strips only)
    # Tested stable: 3-20 MHz over 5m cables
    neo phys config 0 frequency          # Show current
    neo phys config 0 frequency 5000000  # Set to 5 MHz

neo phys config <index> timing [mode]
    # Get/Set timing mode (Serial strips only)
    # Same as 'neo phys timing' command
    neo phys config 0 timing             # Show current
    neo phys config 0 timing auto_legacy # Set mode

neo phys config <index> gamma [value]
    # Get/Set gamma correction value (1.0-4.0)
    # 1.0 = disabled (linear), 2.2 = sRGB, 2.8 = recommended for LEDs
    neo phys config 0 gamma              # Show current value
    neo phys config 0 gamma 2.8          # Set gamma to 2.8
    neo phys config 0 gamma 1.0          # Disable (linear)

neo phys config <index> skipfirst [count]
    # Get/Set how many first LEDs to skip (force to black)
    # Useful for dummy/sacrificial LEDs (0-255)
    neo phys config 0 skipfirst          # Show current value
    neo phys config 0 skipfirst 1        # Skip first LED
    neo phys config 0 skipfirst 0        # Disable (default)

neo phys config <index> skipmask init
    # Initialize skip mask for flexible LED skipping
    # Allocates bitset (1 bit per LED)
    neo phys config 0 skipmask init

neo phys config <index> skipmask set <led> <0|1>
    # Set skip status for individual LED
    # 1 = skip (force black), 0 = enable
    neo phys config 0 skipmask set 0 1   # Skip LED#0
    neo phys config 0 skipmask set 15 1  # Skip LED#15
    neo phys config 0 skipmask set 15 0  # Re-enable LED#15

neo phys config <index> skipmask list
    # List all skipped LEDs in mask
    neo phys config 0 skipmask list

neo phys config <index> skipmask clear
    # Clear skip mask and free memory
    neo phys config 0 skipmask clear
```

### Virtual Strip Commands

```bash
neo virt add <count> [colorOrder]
    # Create virtual strip
    # Examples:
    neo virt add 72                # 72 LEDs, GRB (default)
    neo virt add 100 RGB           # 100 LEDs, RGB order
    neo virt add 150 RGBW          # 150 LEDs, RGBW (4-channel)
    neo virt add 150 RGBCCT        # 150 LEDs, RGBCCT (5-channel: RGB+WW+CW)

neo virt del <index>
    # Delete virtual strip
    neo virt del 0

neo virt attach <virtIndex> <physIndex> [offset]
    # Attach physical strip to virtual strip
    # Offset is auto-calculated if omitted
    neo virt attach 0 0            # Auto offset (0)
    neo virt attach 0 1            # Auto offset (after strip 0)
    neo virt attach 0 2 50         # Manual offset at LED 50

neo virt detach <virtIndex> <physIndex>
    # Detach physical strip from virtual strip
    neo virt detach 0 1

neo virt list
    # List all virtual strips with attachments
```

### Segment Commands

```bash
neo seg add <virtIndex> <startLed> <endLed>
    # Create segment in virtual strip
    # Examples:
    neo seg add 0 0 35             # Segment 0: LEDs 0-35
    neo seg add 0 36 71            # Segment 1: LEDs 36-71
    neo seg add 0 10 20            # Segment 2: LEDs 10-20 (overlap OK)

neo seg del <index>
    # Delete segment
    neo seg del 0

neo seg list
    # List all segments with details

neo seg grouping <segIndex> <value>
    # Set LED grouping (LEDs per group)
    neo seg grouping 0 3           # 3 LEDs show same color

neo seg spacing <segIndex> <value>
    # Set spacing between groups (LEDs turned off)
    neo seg spacing 0 1            # 1 LED off between groups

neo seg reverse <segIndex> <0|1>
    # Reverse effect direction
    neo seg reverse 0 1            # Enable reverse direction

neo seg mirror <segIndex> <0|1>
    # Mirror effect from center
    neo seg mirror 0 1             # Enable mirroring

neo seg offset <segIndex> <value>
    # Shift effect start position
    neo seg offset 0 5             # Start effect 5 LEDs in
```

### Effect Commands

```bash
neo effects
    # List all available effects with IDs and parameter counts

neo effect set <segIndex> <effectId|name>
    # Assign effect to segment (with default parameters)
    # Effect IDs (full list via `neo effects`):
    #   0=Solid  1=Wipe  2=Rainbow  3=Pride2015  4=Juggle  5=BPM
    #   6=Cylon  7=Test  8=Fire  9=Theater Chase  10=Sparkle
    #   11=Breathing  12=Strobe  13=Comet  14=Noise  15=Palette
    #   16=Lightning  17=Gradient  18=Candle  19=Scroll Text
    #   20=Clock 2D  21=Snake 2D  22=Matrix 2D  23=Tetris 2D  24=TRON
    #   25=Starfield Warp  26=Plasma Nebula  27=UFO Swarm
    #   28=Game of Life 2D  29=DNA 2D  30=Aurora 2D  31=Lissajous 2D  32=Metaballs 2D
    # Examples:
    neo effect set 0 0             # Solid color on Segment 0
    neo effect set 1 2             # Rainbow on Segment 1
    neo effect set 2 6             # Cylon on Segment 2

neo effect config <segIndex>
    # Show all effect parameters for segment
    # Displays parameter names, types, and current values
    neo effect config 0            # Show parameters for Segment 0

neo effect config <segIndex> get <paramIndex>
    # Get specific parameter value
    neo effect config 0 get 0      # Get parameter 0 (e.g., Speed)
    neo effect config 1 get 1      # Get parameter 1 (e.g., Hue)

neo effect config <segIndex> set <paramIndex> <value>
    # Set specific parameter value
    # Examples:
    neo effect config 0 set 0 150  # Set Speed to 150
    neo effect config 1 set 1 128  # Set Hue to 128
    neo effect config 2 set 2 8    # Set EyeSize to 8

neo color <segIndex> <r> <g> <b> [w]
    neo color <segIndex> <r> <g> <b> <ww> <cw>     # RGBCCT (RGB+WW+CW)
    # Set primary color for segment
    neo color 0 255 0 0            # Red
    neo color 1 0 255 0            # Green
    neo color 2 0 0 255 128        # Blue + 50% white (RGBW)

neo brightness <segIndex> <value>
    # Set software brightness (0-255, all LED types)
    neo brightness 0 128           # 50% brightness
    neo brightness 1 255           # 100% brightness

neo hwbrightness <segIndex> <value>
    # Set hardware brightness (0-255, APA102/SK9822 only)
    # Does not reduce color depth like software brightness
    neo hwbrightness 0 200         # 78% hardware brightness
```

### Effektmanager & Cue Commands

Run timed effect-cue sequences (Effektmanager) on a segment. Segment indices are 0-based.

```bash
neo em                          # EM status table for all segments
neo em status [seg]             # EM status (all segments or one)
neo em dump <seg>               # Dump active EM header + runtime state for one segment
neo em start <seg> <em>         # Start Effektmanager <em> (1-16) on segment <seg>
neo em stop <seg>               # Stop Effektmanager on segment <seg>
neo em cue <seg> <cue>          # Trigger cue <cue> of the active EM on segment <seg>
neo em ?                        # Detailed Effektmanager help

# Cue shortcuts (alias for the em cue / em dump actions)
neo cue                         # Cue table for all segments
neo cue list [all|seg]         # Cue table: active EMs (default), all configured EMs ('all'), or one segment
neo cue <seg> <cue>             # Trigger cue <cue> of the active EM on segment <seg>
neo cue ?                       # Detailed cue help
neo cue color 1 1 1 0 0 0 180 20 # Primary cue colour, independent WW/CW
neo cue color 1 1 2 0 0 255 0 0  # Secondary cue colour

# Examples
neo em start 0 3                # Start EM 3 on segment 0
neo em cue 0 2                  # Jump to cue 2 on segment 0
neo cue list 0                  # List configured cues of the active EM on segment 0
```

### Effektkette (Chain) Commands

Configure and drive the distributed virtual band (one effect across multiple devices). Segment indices are 0-based.

```bash
neo chain                              # Chain status table for all segments
neo chain status [seg]                 # Effektkette status (all segments or one)
neo chain set <seg> <off|master|slave> # Set Effektkette mode for a segment
neo chain override <seg> <0|1>         # Set slave local-override flag
neo chain trigger <seg>                # Send sync telegram now (master segment)
neo chain ?                            # Detailed Effektkette help

# Examples
neo chain set 0 master                 # Make segment 0 the chain master
neo chain set 0 slave                  # Make segment 0 a chain slave
neo chain trigger 0                    # Re-broadcast the master sync telegram
```

### Testing Commands

Available when compiled with `-DOPENKNX_NEOPIXEL_TESTS`:

```bash
neo test anim start             # Start animation test
neo test anim stop              # Stop animation test
neo test simple start           # Start simple test (color cycle)
neo test simple stop            # Stop simple test
```

### Benchmark Commands

Available when compiled with `-DOPENKNX_NEOPIXEL_BENCHMARK`:

```bash
neo benchmark led <count>       # Benchmark LED count scaling
neo benchmark update            # Benchmark update performance
neo benchmark driver            # Test different driver types
neo benchmark effect            # Compare effect performance
```

### Debug Output

Available when compiled with `-DOPENKNX_NEOPIXEL_TRACE1`:

Enables detailed debug logging for:
- Hardware initialization (PIO/RMT allocation, GPIO configuration)
- Configuration validation (color order, timing parameters)
- Performance metrics (update times, frame rates)
- Driver-specific operations (SPI transfers, PIO state machine setup)

Output is sent to the serial console at 115200 baud.

---

## API Reference

### NeoPixel Module

```cpp
class NeoPixel : public OpenKNX::Module {
public:
    // Strip Management
    PhysicalStrip* addStrip(uint8_t pin, uint16_t ledCount, 
                           LedProtocol protocol = LedProtocol::WS2812B);
    VirtualStrip* addVirtualStrip(uint16_t ledCount, 
                                 ColorOrder order = ColorOrder::GRB);
    Segment* addSegment(uint8_t virtStripIndex, 
                       uint16_t startLed, uint16_t endLed);
    
    // Update Control (4-Phase Pipeline)
    void update(uint32_t deltaTime);
    void updateEffects(uint32_t deltaTime);
    void applyPowerLimit();
    void syncAll();
    bool showAll();
    void updateAll();
    void clearAll();
    void setAutoUpdate(bool enable);
    void setUpdateSpeed(UpdateSpeed speed);
    void setUpdateInterval(uint32_t intervalMs);
    
    // Access
    NeoPixelManager* getManager();
};

extern NeoPixel neoPixelModule;  // Global instance
```

### NeoPixelManager

```cpp
class NeoPixelManager {
public:
    // Physical Strip Management
    PhysicalStrip* addPhysicalStrip(uint8_t pin, uint16_t ledCount,
                                   LedProtocol protocol);
    PhysicalStrip* addStrip(uint8_t pin, uint16_t ledCount, 
                           LedProtocol protocol = LedProtocol::WS2812B,
                           ColorOrder order = ColorOrder::RGB,
                           TimingMode timingMode = TimingMode::AUTO);
    bool removePhysicalStrip(uint8_t index);
    PhysicalStrip* getPhysicalStrip(uint8_t index);
    uint8_t getPhysicalStripCount() const;
    
    // Virtual Strip Management
    VirtualStrip* addVirtualStrip(uint16_t ledCount, ColorOrder order);
    bool removeVirtualStrip(uint8_t index);
    VirtualStrip* getVirtualStrip(uint8_t index);
    uint8_t getVirtualStripCount() const;
    
    // Segment Management
    Segment* addSegment(uint8_t virtStripIndex, 
                       uint16_t startLed, uint16_t endLed);
    bool removeSegment(uint8_t index);
    Segment* getSegment(uint8_t index);
    uint8_t getSegmentCount() const;
    
    // Update Control (4-Phase Pipeline)
    void update(uint32_t deltaTime);      // Phase 1-4: Full pipeline (non-blocking)
    void updateEffects(uint32_t deltaTime); // Phase 1: Effect calculations only
    void applyPowerLimit();               // Phase 2: Global power scaling
    void syncAll();                       // Phase 3: VirtualStrip → PhysicalStrip sync
    bool showAll();                       // Phase 4: PhysicalStrip → Hardware, one step per call
    void updateAll();                     // Phase 2-4: Convenience method
    
    // Clear & Reset
    void clearAll();
    void allOff();                        // Clear + updateAll()
    
    // Performance
    ManagerStats getStats() const;
};
```

### PhysicalStrip

```cpp
class PhysicalStrip {
public:
    // Construction
    PhysicalStrip(uint8_t pin, uint16_t ledCount, LedProtocol protocol);
    
    // Pixel Control
    void setPixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b);  // RGB only
    void setPixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b, uint8_t w);  // RGBW (Serial only)
    void setPixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b, uint8_t ww, uint8_t cw);  // RGBCCT (Serial only)
    void setPixel(uint16_t index, uint32_t color);
    void fill(uint8_t r, uint8_t g, uint8_t b, uint8_t w = 0);
    void clear();
    
    // Display Control
    void show();
    void setBrightness(uint8_t brightness);  // Software brightness (0-255)
    
    // Hardware Brightness (SPI only: APA102/SK9822)
    void setHardwareBrightness(uint8_t value);  // 5-bit (0-31), global for all LEDs
    uint8_t getHardwareBrightness() const;
    
    // Timing Control
    TimingMode getTimingMode() const;
    void setTimingMode(TimingMode mode);  // Recreates driver with new timing
    
    // Properties
    uint16_t getLedCount() const;
    LedProtocol getProtocol() const;
    uint8_t getPin() const;
    uint8_t getBytesPerLed() const;
    
    // Buffer Access
    uint8_t* getBuffer();
    const uint8_t* getBuffer() const;
    
    // Driver
    IHardwareDriver* getDriver() const;
};
```

### VirtualStrip

```cpp
class VirtualStrip {
public:
    // Construction
    VirtualStrip(uint16_t ledCount, ColorOrder order = ColorOrder::GRB);
    
    // Physical Strip Management
    bool attachPhysical(PhysicalStrip* physical, uint16_t offset = UINT16_MAX);
    bool detachPhysical(PhysicalStrip* physical);
    
    // Pixel API
    void setPixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b);
    void setPixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b, uint8_t w);        // RGBW
    void setPixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b, uint8_t ww, uint8_t cw); // RGBCCT
    void fill(uint8_t r, uint8_t g, uint8_t b, uint8_t w = 0);
    void clear();
    
    // Buffer Access
    uint8_t* getBuffer();
    
    // Sync & Transfer
    void mapToPhysical();
};
```

### Segment

```cpp
class Segment {
public:
    // Construction
    Segment(VirtualStrip* strip, uint16_t startLed, uint16_t endLed);
    
    // Properties
    uint16_t getStartLed() const;
    uint16_t getEndLed() const;
    uint16_t getLength() const;           // Virtual length (for effects)
    uint16_t getPhysicalLength() const;   // Physical LED count
    VirtualStrip* getVirtualStrip() const;
    
    // Grouping & Spacing (Effect Transformation)
    void setGrouping(uint16_t grouping);  // LEDs per group (1 = no grouping)
    void setSpacing(uint16_t spacing);    // LEDs to skip between groups (0 = none)
    void setReverse(bool reverse);        // Reverse effect direction
    void setMirror(bool mirror);          // Mirror effect from center
    void setOffset(uint16_t offset);      // Shift effect start position
    
    uint16_t getGrouping() const;
    uint16_t getSpacing() const;
    bool getReverse() const;
    bool getMirror() const;
    uint16_t getOffset() const;
    
    // Effect Management
    void setEffect(Effect* effect, bool initializeDefaults = false);
    Effect* getEffect() const;
    
    // State Machine
    void update(uint32_t deltaTime);
    void pause();
    void resume();
    void stop();
    bool isRunning() const;
    
    // Configuration
    void setColor(uint8_t r, uint8_t g, uint8_t b);                    // RGB
    void setColor(uint8_t r, uint8_t g, uint8_t b, uint8_t w);         // RGBW
    void setColor(uint8_t r, uint8_t g, uint8_t b, uint8_t ww, uint8_t cw); // RGBCCT
    void setBrightness(uint8_t brightness);
    EffectConfig& getConfig();
    EffectState& getState();
};
```

### Segment Effect Transformations

The Segment class provides powerful transformations to modify how effects are displayed:

#### Grouping

Multiple physical LEDs display the same color as one "logical pixel":

```cpp
segment->setGrouping(3);  // Every 3 LEDs show the same color

// Physical LEDs: [111][222][333][444]  (12 LEDs)
// Effect sees:     0    1    2    3    (4 virtual pixels)
```

**Use cases:**
- Low-resolution strips that need chunky effects
- Simulating large pixels
- Reducing computational complexity for long strips

#### Spacing

Skip LEDs between groups (turn them off):

```cpp
segment->setGrouping(2);  // 2 LEDs per group
segment->setSpacing(1);   // 1 LED off between groups

// Physical LEDs: [GG_GG_GG_GG_]  (12 LEDs, G=group, _=off)
// Effect sees:    0  1  2  3    (4 virtual pixels)
```

**Use cases:**
- Christmas light patterns (every Nth LED)
- Sparse decorations
- Power saving (fewer LEDs lit)

#### Reverse Direction

Run effects backwards:

```cpp
segment->setReverse(true);   // Effect runs right-to-left

// Normal:   Effect pixel 0 → Physical LED 0
// Reverse:  Effect pixel 0 → Physical LED (length-1)
```

**Use cases:**
- Symmetrical installations (two strips facing each other)
- Wipe effects going "up" instead of "down"
- Matching effect direction to physical layout

#### Mirror Effect

Mirror the effect from the center outward:

```cpp
segment->setMirror(true);    // Effect is mirrored from center

// Physical LEDs:  [0 1 2 3 4 5 6 7]  (8 LEDs)
// Effect output:  [A B C D D C B A]  (mirrored at center)
```

**Use cases:**
- Symmetrical light bars
- Center-outward animations
- Theatrical/stage lighting effects
- Automotive front/rear light bars

#### Offset

Shift the effect start position (with wrap-around):

```cpp
segment->setOffset(5);       // Effect starts 5 LEDs into the strip

// Effect pixel 0 appears at physical LED 5
// Effect wraps around: LED (length-1) → LED 0
```

**Use cases:**
- Rotating effects without changing effect code
- Phase-shifting between multiple segments
- Adjusting visual alignment

#### Combined Example

```cpp
// Create a segment with 24 physical LEDs
Segment* seg = new Segment(vstrip, 0, 23);

// Configure transformations
seg->setGrouping(2);    // 2 LEDs per group
seg->setSpacing(1);     // 1 LED off between groups
seg->setMirror(true);   // Mirror from center
seg->setOffset(3);      // Rotate by 3 positions

// Effect now sees 8 virtual pixels (24 / (2+1) = 8)
// Pattern: [AA_BB_CC_DD_DD_CC_BB_AA] with offset rotation
```

#### Virtual vs. Physical Length

With grouping and spacing, the effect sees fewer "virtual pixels" than physical LEDs:

```
Virtual Length = Physical Length / (Grouping + Spacing)

Example: 100 LEDs, Grouping=3, Spacing=2
Virtual Length = 100 / (3+2) = 20 virtual pixels
Effect runs on 20 pixels, each maps to 3 physical LEDs with 2 off
```

Access both:
```cpp
seg->getPhysicalLength();  // Actual LED count (100)
seg->getLength();          // Virtual length for effects (20)
```

### TimingMode Enum

```cpp
enum class TimingMode : uint8_t {
    AUTO = 0,           // 800 kHz (default, auto-calculated from CPU freq)
    AUTO_LEGACY = 1,    // 960 kHz - Optimized for WS2812C/D onboard LEDs (adapts to CPU freq)
    SLOW_20PCT = 2,     // 640 kHz (0.80× multiplier)
    SLOW_15PCT = 3,     // 680 kHz (0.85× multiplier)
    SLOW_10PCT = 4,     // 720 kHz (0.90× multiplier)
    SLOW_5PCT = 5,      // 760 kHz (0.95× multiplier)
    FAST_5PCT = 6,      // 840 kHz (1.05× multiplier)
    FAST_10PCT = 7,     // 880 kHz (1.10× multiplier)
    FAST_15PCT = 8,     // 920 kHz (1.15× multiplier)
    FAST_20PCT = 9,     // 960 kHz (1.20× multiplier)
    FAST_25PCT = 10     // 1000 kHz (1.25× multiplier)
};
```

**Usage Examples:**

```cpp
// Default AUTO mode (800 kHz)
auto strip = npxmgr->addStrip(9, 64, LedProtocol::WS2812B);

// Legacy mode for RP2350 onboard LED
auto onboardLed = npxmgr->addStrip(12, 1, LedProtocol::WS2812B, 
                                   ColorOrder::RGB, TimingMode::LEGACY_125MHZ);

// Runtime timing change
strip->setTimingMode(TimingMode::FAST_10PCT);

// Get current timing
TimingMode currentMode = strip->getTimingMode();
```

**When to Use Each Mode:**

- **AUTO**: Default for external LED strips
- **LEGACY_125MHZ**: RP2350/RP2040 onboard LEDs (XIAO RP2350/RP2040)
- **SLOW_***: Long cable runs, timing-sensitive clones, signal integrity issues
- **FAST_***: High-speed refresh, overclocked systems, fast-compatible strips

### Effect System

```cpp
// Base Effect Interface
class Effect {
public:
    virtual void update(Segment* segment, uint32_t deltaTime) = 0;
    virtual void reset() {}
    virtual const char* getName();
    virtual bool isDone(const Segment* segment) const;
};

// Built-in effects are pool instances accessed via EffectPool getters; segments keep
// the runtime state (buffer effects: own instance when the pool instance renders another segment).
namespace EffectPool {
    Effect*  getEffectByIndex(uint8_t id); // stable id 0..32 (see `neo effects`); nullptr for an effect compiled out by NEOPIXEL_DISABLE_*
    Effect*  getEffectOrSolid(uint8_t id); // as getEffectByIndex, but Solid for a compiled-out effect; nullptr only for an id >= getEffectCount()
    uint8_t  getEffectCount();             // 33: every id, compiled-out effects included

    // Per-effect getters also exist, e.g.:
    Effect* getSolid();    // ID 0
    Effect* getWipe();     // ID 1
    Effect* getRainbow();  // ID 2
    // ... getCylon() ID 6, getFire() ID 8, getTetris2D() ID 23, getMetaballs2D() ID 32
}
```

---

## Examples

### Example 1: Single Strip with Rainbow Effect

```cpp
#include "OpenKNX.h"
#include "NeoPixel.h"

void setup() {
    openknx.init(0);
    openknx.addModule(13, neoPixelModule);
    openknx.setup();
    
    // Create physical strip
    auto strip = neoPixelModule.addStrip(9, 64, LedProtocol::WS2812B);
    
    // Create virtual strip and attach physical
    auto virt = neoPixelModule.addVirtualStrip(64);
    virt->attachPhysical(strip);
    
    // Create segment covering all LEDs
    auto segment = neoPixelModule.addSegment(0, 0, 63);
    segment->setEffect(EffectPool::getEffectOrSolid(2));  // Rainbow (effect number 2; Solid if compiled out)
    segment->setBrightness(128);
    
    // Enable auto-update
    neoPixelModule.setAutoUpdate(true);
    neoPixelModule.setUpdateSpeed(UpdateSpeed::NORMAL);
}

void loop() {
    openknx.loop();
}
```

### Example 2: Multi-Strip Composition

```cpp
void setup() {
    openknx.init(0);
    openknx.addModule(13, neoPixelModule);
    openknx.setup();
    
    // Create three physical strips
    auto strip1 = neoPixelModule.addStrip(9, 100, LedProtocol::WS2812B);
    auto strip2 = neoPixelModule.addStrip(10, 64, LedProtocol::WS2812B);
    auto strip3 = neoPixelModule.addStrip(11, 8, LedProtocol::SK6812);  // RGBW
    
    // Create virtual strip (total 172 LEDs)
    auto virt = neoPixelModule.addVirtualStrip(172);
    
    // Attach physical strips (auto offset calculation)
    virt->attachPhysical(strip1);  // Offset: 0
    virt->attachPhysical(strip2);  // Offset: 100
    virt->attachPhysical(strip3);  // Offset: 164
    
    // Create segments with different effects
    auto seg1 = neoPixelModule.addSegment(0, 0, 99);    // Strip 1
    auto seg2 = neoPixelModule.addSegment(0, 100, 163); // Strip 2
    auto seg3 = neoPixelModule.addSegment(0, 164, 171); // Strip 3
    
    seg1->setEffect(EffectPool::getEffectOrSolid(2));  // Rainbow
    seg2->setEffect(EffectPool::getEffectOrSolid(6));  // Cylon
    seg3->setEffect(EffectPool::getSolid());           // Solid white
    seg3->setColor(0, 0, 0, 255);  // Pure white on W channel
    
    // Enable auto-update
    neoPixelModule.setAutoUpdate(true);
    neoPixelModule.setUpdateSpeed(UpdateSpeed::FAST);
}
```

### Example 3: Dynamic Control

```cpp
uint32_t lastChange = 0;
uint8_t currentEffect = 0;

void loop() {
    openknx.loop();
    
    // Change effect every 10 seconds
    if (millis() - lastChange > 10000) {
        auto segment = neoPixelModule.getManager()->getSegment(0);
        if (segment) {
            currentEffect = (currentEffect + 1) % EffectPool::getEffectCount();  // Cycle through all effect numbers
            Effect* effect = EffectPool::getEffectOrSolid(currentEffect);       // compiled-out number: Solid
            if (effect) segment->setEffect(effect);                             // nullptr only out of range
            
            // Random brightness
            uint8_t brightness = random(64, 255);
            segment->setBrightness(brightness);
            
            logInfoP("Changed to effect %d, brightness %d", currentEffect, brightness);
        }
        lastChange = millis();
    }
}
```

### Example 4: RGBW Strip with White Channel

```cpp
void setup() {
    openknx.init(0);
    openknx.addModule(13, neoPixelModule);
    openknx.setup();
    
    // SK6812 RGBW strip
    auto strip = neoPixelModule.addStrip(9, 30, LedProtocol::SK6812);
    auto virt = neoPixelModule.addVirtualStrip(30, ColorOrder::GRBW);
    virt->attachPhysical(strip);
    
    // Create three segments
    auto seg1 = neoPixelModule.addSegment(0, 0, 9);    // First 10 LEDs
    auto seg2 = neoPixelModule.addSegment(0, 10, 19);  // Middle 10 LEDs
    auto seg3 = neoPixelModule.addSegment(0, 20, 29);  // Last 10 LEDs
    
    // Segment 1: Pure RGB color (no white)
    seg1->setEffect(EffectPool::getSolid());
    seg1->setColor(255, 0, 0, 0);  // Red
    
    // Segment 2: RGB + White
    seg2->setEffect(EffectPool::getSolid());
    seg2->setColor(0, 255, 0, 128);  // Green + 50% white
    
    // Segment 3: Pure white
    seg3->setEffect(EffectPool::getSolid());
    seg3->setColor(0, 0, 0, 255);  // White channel only
    
    // Update once
    neoPixelModule.updateAll();
}
```

### Example 5: Performance Monitoring

```cpp
uint32_t lastPrint = 0;

void loop() {
    openknx.loop();
    
    // Print performance stats every 5 seconds
    if (millis() - lastPrint > 5000) {
        auto stats = neoPixelModule.getManager()->getStats();
        
        logInfoP("Performance:");
        logInfoP("  FPS: %.1f", stats.fps);
        logInfoP("  Update time: %lu µs", stats.avgUpdateTime);
        logInfoP("  CPU: %.2f%%", stats.cpuPercent);
        logInfoP("  Strips: %d physical, %d virtual", 
                 stats.physicalStripCount, stats.virtualStripCount);
        logInfoP("  Segments: %d", stats.segmentCount);
        
        lastPrint = millis();
    }
}
```

### Example 6: RP2350 with Onboard and External LEDs

```cpp
void setup() {
    openknx.init(0);
    openknx.addModule(13, neoPixelModule);
    openknx.setup();
    
    NeoPixelManager* mgr = neoPixelModule.getManager();
    
    // Onboard LED on XIAO RP2350 (requires legacy timing)
    auto onboardStrip = mgr->addStrip(OKNXHW_OPENKNXIAO_NEOPIXEL, 1, LedProtocol::WS2812B, 
                                      ColorOrder::RGB, 
                                      TimingMode::LEGACY_125MHZ);
    onboardStrip->init();
    
    // External LED strip (auto timing)
    auto externalStrip = mgr->addStrip(OKNXHW_OPENKNXIAO_D4, 64, LedProtocol::WS2812B, 
                                       ColorOrder::RGB); // Default is auto timing
    externalStrip->init();
    
    // Create virtual strips for each
    auto virtOnboard = mgr->addVirtualStrip(1, ColorOrder::RGB);
    auto virtExternal = mgr->addVirtualStrip(64, ColorOrder::RGB);
    
    mgr->attachPhysicalToVirtual(virtOnboard, onboardStrip, 0);
    mgr->attachPhysicalToVirtual(virtExternal, externalStrip, 0);
    
    // Segments with different effects
    auto segOnboard = mgr->addSegment(virtOnboard, 0, 0);
    segOnboard->setEffect(EffectPool::getSolid());
    segOnboard->setPrimaryColor(0, 50, 0, 255);  // Green
    
    auto segExternal = mgr->addSegment(virtExternal, 0, 63);
    segExternal->setEffect(EffectPool::getRainbow());
    
    // Check current timing modes
    openknx.logger.logWithPrefixAndValues("Onboard LED timing", 
        (uint8_t)onboardStrip->getTimingMode());
    openknx.logger.logWithPrefixAndValues("External strip timing", 
        (uint8_t)externalStrip->getTimingMode());
    
    // Enable auto-update
    mgr->setAutoUpdate(true);
}
```

### Example 7: Runtime Timing Adjustment

```cpp
PhysicalStrip* strip = nullptr;

void setup() {
    openknx.init(0);
    openknx.addModule(13, neoPixelModule);
    openknx.setup();
    
    NeoPixelManager* mgr = neoPixelModule.getManager();
    
    // Create strip with default timing
    strip = mgr->addStrip(9, 64, LedProtocol::WS2812B);
    strip->init();
    
    auto virt = mgr->addVirtualStrip(64, ColorOrder::RGB);
    mgr->attachPhysicalToVirtual(virt, strip, 0);
    
    auto seg = mgr->addSegment(virt, 0, 63);
    seg->setEffect(EffectPool::getSolid());
    seg->setPrimaryColor(255, 0, 0, 255);  // Red
    
    mgr->setAutoUpdate(true);
}

void loop() {
    openknx.loop();
    
    // Example: Adjust timing if flickering detected
    static bool adjusted = false;
    if (!adjusted && millis() > 5000) {
        // Try slower timing after 5 seconds
        openknx.logger.log("Adjusting timing to SLOW_10PCT...");
        strip->setTimingMode(TimingMode::SLOW_10PCT);
        adjusted = true;
    }
    
    // Console command can also change timing:
    // neo phys timing 0 slow10
}
```

---

## Performance

### Benchmarks (RP2040 @ 133 MHz)

| Operation | Time | Notes |
|-----------|------|-------|
| Update 64 LEDs (WS2812B) | ~22 µs | Effect calculation |
| DMA Transfer (64 LEDs) | ~2 µs | Non-blocking |
| Total CPU @ 30 FPS | 0.07% | Hardware accelerated |

### Memory Usage

```
Component                        RAM Usage
──────────────────────────────────────────
NeoPixelManager                  ~200 bytes
PhysicalStrip (per strip)        ~150 bytes
  + LED buffer (64 LEDs RGB)     192 bytes
VirtualStrip (72 LEDs)           ~70 bytes
  + LED buffer                   216 bytes
Segment (per segment)            ~180 bytes
Effect instances (shared)        ~200 bytes total
──────────────────────────────────────────
Example Config (2 strips, 1 virtual, 2 segments)
Total RAM                        ~1.4 KB
```

---

## 2D / 3D Matrix Support

Any `Segment` can be configured as a 2D or 3D LED matrix. The physical LED chain is always 1D on the wire — the geometry is a pure software interpretation layer inside `Segment`.

### Setup

```cpp
// 16×16 WS2812B matrix — single GPIO, serpentine row wiring
Segment* seg = mgr->addSegment(vstrip, 0, 255);
seg->setGeometry(16, 16, LedTopology::ROWS_SERPENTINE);

// Paint pixels by coordinate
seg->setPixelXY(3, 7, 255, 0, 0);    // (col=3, row=7) = red
seg->setPixelXY(0, 0, 0, 255, 0);    // top-left = green
```

### Topologies

| Value | Wiring |
|-------|--------|
| `LINEAR_1D` | No matrix (default, 1D strip) |
| `ROWS_SERPENTINE` | →→ ←← →→ (most WS2812B panels) |
| `ROWS_LINEAR` | →→ →→ →→ (all rows same direction) |
| `COLS_SERPENTINE` | ↓↑↓↑ (column-major, alternating) |
| `COLS_LINEAR` | ↓↓↓↓ (column-major, same direction) |
| `ROWS_SERPENTINE_3D` | 3D volume, serpentine rows |
| `COLS_LINEAR_TILED` | Tiled panel-chain, columns linear inside each panel block |
| `COLS_SERP_TILED` | Tiled panel-chain, columns serpentine inside each panel block |

For tiled topologies, `matrix depth` is interpreted as tile block height (for example `8` for chained `32x8` panels).

### Index mapping

```cpp
uint16_t idx = seg->xyToIndex(x, y);    // 2D → linear
uint16_t idx = seg->xyzToIndex(x, y, z); // 3D → linear
```

### Effect routing

`Segment::update()` routes automatically:
- `is3D()` + effect supports 3D → `update3D()`
- `is2D()` + effect supports 2D → `update2D()`
- Otherwise → `update()` (all existing 1D effects work on 2D segments, rendered line by line)

### 2D Effects (built-in)

| Effect | Description |
|--------|-------------|
| `ScrollTextEffect` | Horizontal scrolling 5×7 font; per-segment text (default "OpenKNX NeoPixel") |
| `Clock2DEffect` | Digital HH:MM or HH:MM:SS using `openknx.time.getLocalTime()` |
| `Snake2DEffect` | Auto-playing snake across the matrix |
| `Matrix2DEffect` | "Digital rain" falling-code columns |
| `Tetris2DEffect` | Auto-playing Tetris with stacking blocks & line clears |
| `Tron2DEffect` | Light-cycle trails |
| `StarfieldWarp2DEffect` | Warp-speed starfield |
| `PlasmaNebula2DEffect` | Animated plasma / nebula field |
| `UfoSwarm2DEffect` | Swarming UFO sprites |
| `GameOfLife2DEffect` | Conway's Game of Life (cellular automaton) |
| `DNA2DEffect` | Rotating DNA double helix (two anti-phase sine strands) |
| `Aurora2DEffect` | Aurora / northern lights — soft flowing light curtains |
| `Lissajous2DEffect` | Animated Lissajous figure with drifting phase + afterglow |
| `Metaballs2DEffect` | Organic metaballs — drifting blobs summed into a field |

`Fire`, `Noise` and `Cylon` are **geometry-aware**: the same effect renders in 1D or 2D depending on the segment's geometry (no separate `*2D` class).

Access any of them via `EffectPool::getEffectOrSolid(<id>)` (Solid when the build leaves the effect out), `EffectPool::getEffectByIndex(<id>)` (nullptr then) or the per-effect getter (e.g. `EffectPool::getTetris2D()`; it is only defined while the effect is in the build, a call to the getter of a compiled-out effect does not link).

### Writing a custom 2D effect

```cpp
class MyEffect : public Effect {
    uint8_t getCapabilities() const override { return DIM_1D | DIM_2D; }

    void update(Segment* seg, uint32_t dt) override { /* 1D fallback */ }

    void update2D(Segment* seg, uint32_t dt) override {
        const auto& geo = seg->getGeometry();
        for (uint8_t y = 0; y < geo.height; y++)
            for (uint8_t x = 0; x < geo.width; x++)
                seg->setPixelXY(x, y, x * 16, y * 16, 0);
    }
};
```

---

## Effektmanager (Cue Sequencer)

The **Effektmanager (EM)** turns a single segment into a self-running light show. Each EM is a timed sequence of **cues** — effect presets that are applied one after another with optional fades, looping and chaining. EMs are configured in ETS and stored in KNX flash, so they survive reboots and run autonomously without any external logic.

### Concept

```
EffektManager (16 instances, stored in KNX flash via ETS)
  └── Cue 1 ─► Cue 2 ─► Cue 3 ─► … ─► Cue N   (up to 10 cues)
        │
        └── applyTo(Segment)  →  effect + parameters + colour + brightness + text

When the last cue ends:  loop ↺   or   chain → next EM   or   stop
```

Any segment can activate any EM via KO or console. The EM runs its cues in order; when a cue's duration elapses it fades out and advances to the next. Interrupting playback (e.g. starting another EM) takes effect immediately.

### Data Model

| Element | Size | Description |
|---------|------|-------------|
| `EffektManagerHeader` | 20 bytes | Name, active cue count, loop flag, next-EM target, enabled flag |
| `EffektCue` | 48 bytes | Effect ID, 10 parameters, RGBW colour, brightness, duration (s), fade (ms), cue name (14), effect text (14) |
| `EffektManagerData` | ~500 B | One header + up to 10 cues |
| **Total** | **~8 KB** | 16 EMs in KNX flash |

Runtime state (active EM, current cue, fade phase, last EM/cue for restore) lives in RAM only and is **not** persisted — except the *last active EM/cue*, which is saved for power-off restore.

### Playback Behaviour

- **Cue duration**: `durationSec = 0` holds the cue until the next external trigger; otherwise the EM auto-advances after the configured seconds.
- **Fade transitions**: `fadeMs` defines a fade-out before the next cue (`0` = hard cut).
- **Loop**: when set, the EM restarts at cue 1 after the last cue.
- **Chain**: `nextEmId` (1–16) starts a follow-up EM when the sequence ends (`0` = stop).
- **Effektkette interaction**: starting an EM on a segment that is part of an Effektkette **pauses** the chain; it resumes when the EM stops.
- **Power-off restore**: the active EM is saved and restarted (from cue 1) after reboot.

### Console Usage

```bash
# Start Effektmanager 3 on segment 0, then watch it run
neo em start 0 3
neo em status              # status table for all segments
neo em dump 0              # header + runtime state for segment 0

# Jump straight to a specific cue of the active EM
neo cue 0 2                # trigger cue 2 on segment 0
neo cue list 0             # list configured cues of the active EM

# Stop and return to normal operation
neo em stop 0
```

> Full command reference: see [Effektmanager & Cue Commands](#effektmanager--cue-commands).

---



### Principle

```
Device A [LED 0..99]     Device B [LED 0..99]     Device C [LED 0..99]
  Cylon eye at pos 50:
    ●●●                                                              ← only A lights up
                              ●●●                                    ← only B lights up
                                                    ●●●              ← only C lights up
```

All devices run `f(t, totalLength=300)`. Each renders only its window `[offset .. offset+localLen-1]`. Pixels outside the window are silently dropped — **no effect code changes needed**.

### API

```cpp
// Configure segment as part of a 300-LED virtual band starting at offset 100
seg->setVirtualBand(300, 100);

// getLength() now returns 300 — effects compute in full virtual space
// setPixel(i, ...) silently drops pixels outside [100..199]
```

### ETS Configuration (Master on Device A, Slaves on B and C)

| Parameter | Device A | Device B | Device C |
|-----------|----------|----------|----------|
| Effektkette Modus | Master | Slave | Slave |
| Gesamtlänge | 300 | 300 | 300 |
| Mein Offset | 0 | 100 | 200 |
| Sync-Gruppe K40 | 5/1/42 | 5/1/42 | 5/1/42 |
| Slave-Timeout | — | 30 s | 30 s |

When the Master's effect KO changes, it automatically sends a 6-byte sync telegram. Slaves apply the effect with their configured offset. After the watchdog timeout without sync, slaves turn off.

---

## Troubleshooting

### Q: LEDs show wrong colors
**A:** Check color order setting. Try different ColorOrder values (RGB, GRB, BGR, RGBW, GRBW).

```cpp
auto virt = neoPixelModule.addVirtualStrip(64, ColorOrder::RGB);  // Try different orders
```

### Q: LEDs flicker or show random colors
**A:** 
1. Add 470Ω resistor on data line
2. Add 1000µF capacitor between VCC and GND
3. Keep data wire short (<30cm)
4. Ensure proper power supply

### Q: First LED always wrong color
**A:** Common with WS2812B. Add a dummy LED at the start or use a level shifter.

### Q: RP2350 onboard LED not working
**A:** Onboard LEDs (XIAO RP2350) require legacy 125MHz-based timing:

```cpp
auto strip = mgr->addStrip(OKNXHW_OPENKNXIAO_NEOPIXEL, 1, LedProtocol::WS2812B, ColorOrder::RGB, 
                          TimingMode::LEGACY_125MHZ);
```

Or via console:
```bash
neo phys timing 0 legacy
```

### Q: LEDs work on RP2040 but not on RP2350
**A:** Different CPU frequencies (125 MHz vs 150 MHz) affect timing. Try:

1. Legacy timing mode: `TimingMode::LEGACY_125MHZ`
2. Slightly slower timing: `TimingMode::SLOW_5PCT` or `SLOW_10PCT`
3. Check actual bitrate with: `neo phys timing 0 info`

```cpp
// If flickering on RP2350, try slower timing
strip->setTimingMode(TimingMode::SLOW_10PCT);
```

### Q: Flickering or glitches only on RP2350
**A:**
1. **Try LEGACY_125MHZ mode first** (especially for onboard LEDs)
2. Use level shifter for 5V data signal
3. Adjust timing via console: `neo phys timing 0 slow5`
4. Check console for timing details: `neo phys timing 0 info`

### Q: Performance issues / low FPS
**A:**
1. Reduce update interval: `neo speed slow`
2. Reduce LED count or segment count
3. Use simpler effects
4. Check `neo perf` for diagnostics

### Q: Strip not updating
**A:**
1. Check if auto-update is enabled: `neo auto on`
2. Call `neoPixelModule.updateAll()` manually
3. Verify virtual strip attachments: `neo virt list`
4. Check segment configuration: `neo seg list`

### Q: Out of memory errors
**A:** Reduce resource limits in `platformio.ini`:
```ini
build_flags =
    -DNEOPIXEL_MAX_PHYSICAL_STRIPS=4
    -DNEOPIXEL_MAX_VIRTUAL_STRIPS=2
    -DNEOPIXEL_MAX_SEGMENTS=8
```

### Q: How do I control LEDs from KNX?
**A:** Not yet implemented. Planned for future release via GroupObjects.

### Q: My power supply is getting hot / voltage drops
**A:** Enable power management to limit current draw:
```cpp
mgr->setMaxCurrent(3000);  // Limit to 3A
mgr->getPowerManager()->setLedProfile(LedProfiles::WS2812B);
```
See the **Power Management** section below for details.

---

## Power Management & Current Limiting

**IMPORTANT:** High-power LED installations can exceed your power supply's capacity, causing:
- Voltage drops (LEDs flicker or change color)
- Overheating power supplies
- Damaged hardware or fire hazards
- Unexpected behavior (brownouts, resets)

OFM-NeoPixel includes **software-based current limiting** to prevent these issues.

### How It Works

#### 1. Current Calculation

Each LED color channel draws current proportional to its brightness:

```
Current(channel) = MaxCurrent(channel) × (Brightness / 255)
Current(LED) = Current(R) + Current(G) + Current(B)

RGBW:   Current(LED) += Current(W)
RGBCCT: Current(LED) += Current(WW) + Current(CW)
```

`PowerManager` sums `value × MaxCurrent(channel)` over all channels and LEDs and divides by 255 once at the end; dividing each channel term on its own drops up to 1 mA per channel and LED (a 200-LED SK6812 strip at 8 mA per channel read 1000 mA instead of 1342 mA).

SPI strips (APA102/SK9822, WS2801, LPD8806, LPD6803, P9813) are measured through their driver: `IHardwareDriver::getLedLevels()` decodes start frames, dummy LED, word layout and packed channels back to R, G, B plus the 5-bit global brightness, so framing bytes are never counted as colour. APA102: `Current = sum(value x MaxCurrent(channel)) / 255 x brightness5 / 31`.

**Example:** WS2812B at full white (R=255, G=255, B=255)
```
Current = (20mA × 255/255) + (20mA × 255/255) + (20mA × 255/255)
        = 20mA + 20mA + 20mA
        = 60mA per LED
```

For 100 LEDs at full brightness: **100 × 60mA = 6000mA (6A)**

#### 2. Automatic Brightness Scaling

When total current exceeds the configured limit, **all pixel values are proportionally reduced**:

```
Scale = MaxCurrent / CalculatedCurrent
ScaledBrightness = OriginalBrightness × Scale
```

**Example:** 100 LEDs drawing 6A with 5A limit
```
Scale = 5000mA / 6000mA = 0.833 (83.3%)
All pixel values multiplied by 0.833
Result: Max current = 5A ✓
```

#### 3. Architecture Flow

```
┌─────────────────┐
│  Effect Update  │  -> Calculates ideal pixel colors
└────────┬────────┘
         ↓
┌─────────────────┐
│ Segment Buffer  │  -> Stores RGB/RGBW/RGBCCT values (0-255)
└────────┬────────┘
         ↓
┌─────────────────┐
│ PowerManager    │  -> Calculates total current
│ ├─ Calculate    │       Sum all pixel currents
│ ├─ Compare      │       vs. MaxCurrent limit
│ └─ Scale        │       Reduce if exceeded
└────────┬────────┘
         ↓
┌─────────────────┐
│ Physical Strip  │  -> Send scaled values to LEDs
│     show()      │
└─────────────────┘
```

### LED Current Profiles

Different LED types have different current consumption:

| LED Type | R (mA) | G (mA) | B (mA) | W (mA) | Total @ White |
|----------|--------|--------|--------|--------|---------------|
| WS2812B  | 20     | 20     | 20     | -      | 60mA          |
| SK6812 RGBW | 20  | 20     | 20     | 20     | 80mA          |
| APA102   | 15     | 15     | 15     | -      | 45mA          |

**5-Channel RGBCCT LED Types:**

| LED Type | R (mA) | G (mA) | B (mA) | WW (mA) | CW (mA) | Total @ White |
|----------|--------|--------|--------|---------|---------|---------------|
| SK6812 RGBCCT | 20 | 20   | 20     | 20      | 20      | 100mA         |
| WS2814 RGBCCT | 20 | 20   | 20     | 20      | 20      | 100mA         |
| WS2805 RGBCCT | 20 | 20   | 20     | 20      | 20      | 100mA         |

**Predefined Profiles:**
```cpp
// RGB (3-channel)
LedProfiles::WS2812B           // 20mA per channel (60mA max)
LedProfiles::APA102            // 15mA per channel (45mA max)

// RGBW (4-channel)
LedProfiles::SK6812_RGBW       // 20mA per channel + W (80mA max)
LedProfiles::CONSERVATIVE      // 20mA all channels (safe default)

// RGBCCT (5-channel: RGB + Warm White + Cool White)
LedProfiles::SK6812_RGBCCT     // 20mA all 5 channels (100mA max)
LedProfiles::WS2814_RGBCCT     // 20mA all 5 channels (100mA max)
LedProfiles::WS2805_RGBCCT     // 20mA all 5 channels (100mA max)
LedProfiles::CONSERVATIVE_5CH  // 20mA all 5 channels (safe default)
```

### Configuration

#### Global Power Limit (Recommended)

Set at manager level - applies to ALL strips:

```cpp
void setup() {
    NeoPixelManager* mgr = neoPixelModule.getManager();
    
    // Set 5A maximum (5V × 5A = 25W max)
    mgr->setMaxCurrent(5000);
    
    // Choose LED profile
    mgr->getPowerManager()->setLedProfile(LedProfiles::WS2812B);
    
    // Enable/disable at runtime
    mgr->setPowerManagementEnabled(true);
}
```

#### Custom LED Profile

For non-standard LEDs with different current draws:

```cpp
// RGB (3-channel)
LedCurrentProfile customRGB(18, 22, 18);

// RGBW (4-channel)
LedCurrentProfile customRGBW(18, 22, 18, 25);  // R, G, B, W in mA

// RGBCCT (5-channel)
LedCurrentProfile customRGBCCT(18, 22, 18, 20, 20);  // R, G, B, WW, CW in mA

mgr->getPowerManager()->setLedProfile(customRGBCCT);
```

### Advanced Power Management Features

#### Power Limit Modes

Three different modes for current limiting:

```cpp
PowerManager* pm = mgr->getPowerManager();

// GLOBAL (default): Total current across all strips
pm->setPowerLimitMode(PowerLimitMode::GLOBAL);
pm->setMaxCurrent(5000);  // 5A total

// PER_CHANNEL: Limit per physical output channel
pm->setPowerLimitMode(PowerLimitMode::PER_CHANNEL);
pm->setMaxCurrentPerChannel(2000);  // 2A per channel

// PER_LED: Limit per individual LED
pm->setPowerLimitMode(PowerLimitMode::PER_LED);
pm->setMaxCurrentPerLed(50);  // 50mA max per LED
```

| Mode | Use Case |
|------|----------|
| `GLOBAL` | Single power supply, total budget |
| `PER_CHANNEL` | Multiple output channels, separate fusing |
| `PER_LED` | Protect LEDs from over-driving |

#### Limiting Curve (Threshold, Auto Brightness Limit)

`NeoPixelManager::applyPowerLimit()` uses one curve for every budget (the GLOBAL budget and each
strip with its own limit):

```cpp
PowerManager* pm = mgr->getPowerManager();
pm->setThresholdPercent(80);       // soft zone starts at 80 % of the limit
pm->setMaxBrightnessPercent(70);   // brightness reached at the limit

// With 1000 mA limit, threshold 80 %, auto brightness limit 70 %:
//  - 0-800 mA:    no limiting
//  - 800-1000 mA: brightness falls linearly from 100 % to 70 %
//  - >1000 mA:    95 % of the limit, at most the 70 % reached at the limit
// Threshold 100 %: no soft zone, full brightness up to the limit, then 95 %.
// Auto brightness limit 100 % (default): no reduction inside the soft zone.
```

`isPowerLimitActive()` reports whether the last frame reduced at least one strip.

#### Slew Rate (GLOBAL budget)

```cpp
pm->setBrightnessSlewRate(20);     // recovery at 20 % per second
```

The shared GLOBAL scale drops at once when the load rises; it rises again by the slew rate in
percent per second (0 and 100 = at once). Strips with their own limit are scaled without slew.
`PowerManager::updateSlewRate()` / `applyCurrentLimit()` are not used by `NeoPixelManager`.

### Per-Strip Power Limit Override

Each physical strip can override the global power management settings independently. This allows mixed configurations where some strips use global limits while others have custom settings.

#### Four Override Modes

```cpp
PhysicalStripConfig* cfg = strip->getConfig();

// Mode 0: Disabled - No power limiting for this strip
cfg->setPowerLimitMode(0);

// Mode 1: Use Global (default) - Inherit global power management
cfg->setPowerLimitMode(1);  // Uses manager's global settings

// Mode 2: Custom (Fixed Value) - Strip-specific fixed mA limit
cfg->setPowerLimitMode(2);
cfg->setMaxCurrentMa(3000);  // 3A limit for THIS strip only

// Mode 3: Custom (Per LED) - Strip-specific mA/LED calculation
cfg->setPowerLimitMode(3);
cfg->setCurrentPerLedMa(60);  // 60mA per LED
// Automatically calculated: Total = LED count × 60mA
```

#### Mode Comparison

| Mode | Description | Use Case | Configuration Required |
|------|-------------|----------|----------------------|
| **0 - Disabled** | No power limiting | Test environments, oversized PSU | None |
| **1 - Use Global** | Inherit global settings | Multiple strips, shared PSU | Global power management enabled |
| **2 - Fixed Value** | Strip-specific mA limit | Dedicated PSU per strip | `setMaxCurrentMa()` |
| **3 - Per LED** | Auto-calculated from mA/LED | Different LED types per strip | `setCurrentPerLedMa()` |

#### Runtime Example

```cpp
void setup() {
    NeoPixelManager* mgr = neoPixelModule.getManager();
    
    // Global power management: 10A total
    mgr->setMaxCurrent(10000);
    mgr->setPowerManagementEnabled(true);
    
    // Strip 0: Use global (default) - shares 10A budget
    auto strip0 = mgr->addStrip(22, 100, LedProtocol::WS2812B, ColorOrder::GRB);
    // strip0->getConfig()->setPowerLimitMode(1);  // Already default
    
    // Strip 1: Custom 3A limit - has own 5V/3A PSU
    auto strip1 = mgr->addStrip(23, 50, LedProtocol::SK6812_RGBW, ColorOrder::GRBW);
    strip1->getConfig()->setPowerLimitMode(2);
    strip1->getConfig()->setMaxCurrentMa(3000);
    
    // Strip 2: Per-LED calculation - 80mA per LED SK6812 RGBW
    auto strip2 = mgr->addStrip(24, 30, LedProtocol::SK6812_RGBW, ColorOrder::GRBW);
    strip2->getConfig()->setPowerLimitMode(3);
    strip2->getConfig()->setCurrentPerLedMa(80);  // 30 LEDs × 80mA = 2400mA total
    
    // Strip 3: Disabled - test environment with oversized PSU
    auto strip3 = mgr->addStrip(25, 20, LedProtocol::WS2812B, ColorOrder::GRB);
    strip3->getConfig()->setPowerLimitMode(0);
}
```

#### ABL (Automatic Brightness Limiting) Per Strip

Each strip with custom power limiting (Mode 2/3) can have independent ABL settings:

```cpp
PhysicalStripConfig* cfg = strip->getConfig();

// Configure ABL for this strip
cfg->setPowerLimitMode(2);               // Custom mode required
cfg->setMaxCurrentMa(2500);              // 2.5A limit
cfg->setPowerLimitThreshold(80);         // Soft zone from 80 % (2 A)
cfg->setAutoBrightnessLimit(70);         // 70 % brightness at 2.5 A

// Same curve as the GLOBAL budget, see "Limiting Curve"
```

**ABL Parameters:**
- **Threshold (%)**: Start of the soft zone (default: 80%)
- **Auto Brightness Limit (%)**: Brightness reached at the limit (default: 100%)
- **Slew Rate (%)**: stored (`setAblSlewRate`), not applied to a strip with its own limit

#### Console Commands

```bash
# View strip power configuration
neo phys config 0

# Change power limit mode
neo phys config 0 powermode 2        # Set to Custom (Fixed Value)
neo phys config 0 maxcurrent 3000    # Set 3A limit
neo phys config 0 threshold 85       # ABL starts at 85%
neo phys config 0 slew 30            # stored, not applied to a strip with its own limit

# Per-LED mode
neo phys config 1 powermode 3        # Set to Custom (Per LED)
neo phys config 1 currentperled 60   # 60mA per LED
```

### Power Monitoring

#### Current of One Strip

```cpp
// Estimate from the strip's current frame, before limiting (serial and SPI strips)
uint32_t stripMa = mgr->measureStripCurrent(physicalStrip);
```

#### Requested vs. Actual Power

```cpp
PowerManager* pm = mgr->getPowerManager();

// After applyCurrentLimit() has been called:

// What LEDs WANT to draw (before limiting)
uint32_t requestedMA = pm->getLastCalculatedCurrent();
float requestedWatts = pm->calculatePowerWatts(nullptr, 0, 0);

// What LEDs ACTUALLY draw (after limiting)
uint32_t actualMA = pm->getActualCurrent();
float actualWatts = pm->getActualPowerWatts();

// Current brightness level (with slew rate)
float currentBrightness = pm->getCurrentBrightnessPercent();

Serial.printf("Requested: %umA (%.2fW), Actual: %umA (%.2fW), Brightness: %.1f%%\n",
              requestedMA, requestedWatts, actualMA, actualWatts, currentBrightness);
```

### Monitoring Power Consumption

#### Real-Time Current/Power Display

```cpp
void loop() {
    // Get estimated power consumption
    float watts = mgr->getTotalPowerWatts();
    
    // Calculate current at 5V
    float amps = watts / 5.0f;
    
    Serial.printf("Power: %.2fW (%.2fA @ 5V)\n", watts, amps);
}
```

#### Via Console

```bash
neo power status     # Show current consumption
neo power limit 3000 # Set 3A limit
neo power profile ws2812b  # Set LED profile
neo power on/off     # Enable/disable limiting
```

### Practical Examples

#### Example 1: Small Installation (100 LEDs)

```cpp
// 100 WS2812B LEDs
// Max: 100 × 60mA = 6A
// Available: 5A USB power supply

mgr->setMaxCurrent(4500);  // Leave 10% safety margin (5A × 0.9)
mgr->getPowerManager()->setLedProfile(LedProfiles::WS2812B);

// Auto-scales: Full white → 75% brightness
```

#### Example 2: Large Installation (500 LEDs)

```cpp
// 500 SK6812 RGBW LEDs
// Max: 500 × 80mA = 40A
// Available: 15A @ 5V power supply

mgr->setMaxCurrent(14000);  // 15A - 1A safety margin
mgr->getPowerManager()->setLedProfile(LedProfiles::SK6812_RGBW);

// Auto-scales: Full white → 35% brightness
```

#### Example 3: Multiple Power Supplies

```cpp
// Split into two independent managers
NeoPixelManager mgr1, mgr2;

// Power supply 1: 5A
mgr1.setMaxCurrent(5000);
auto strip1 = mgr1.addStrip(22, 100, WS2812B);

// Power supply 2: 3A  
mgr2.setMaxCurrent(3000);
auto strip2 = mgr2.addStrip(23, 50, WS2812B);
```

### Brightness Interaction (Important!)

**Segment Brightness vs. Power Limiting:**

The library applies brightness in this order:
1. **Segment Brightness** (`segment->setBrightness(128)`) - Applied when Effect writes pixels
2. **Power Limiting** - Applied globally in `NeoPixelManager::_applyPowerLimit()` (private helper)
3. **VirtualStrip → PhysicalStrip Sync** - `syncAll()` copies scaled buffers with ColorOrder conversion
4. **Hardware Transfer** - `showAll()` sends to LEDs via DMA/PIO/RMT

**Update Pipeline:**
```cpp
// Method 1: Full pipeline with effects (non-blocking)
mgr->update(deltaTime);
// Phase 1: Effects update
// Phase 2-4: Calls updateAll() internally
// Override timing=0 for non-blocking

// Method 2: Manual control (starts a frame; flushFrame() waits for it)
mgr->updateAll();
// _applyPowerLimit()  (private: calculates global power scaling)
// syncAll()           (public: VirtualStrip → PhysicalStrip)
// showAll()           (public: PhysicalStrip → Hardware)
```

**Example:**
```cpp
segment->setBrightness(128);  // 50% brightness
segment->setColor(255, 255, 255);  // White

// Actual values in buffer: (127, 127, 127)
// Power calculation sees: 3 × 20mA × 127/255 = 29.9mA per LED (not 60mA!)
```

**Result:** Power consumption shown in `neo power` reflects **actual** current after segment brightness is applied.

**Why this is correct:**
- Segment brightness is **user intent** ("I want 50% brightness")
- User **wants** reduced power consumption in this case
- Power limiting protects against **unintentional** overload
- Shown power values = real hardware consumption ✓

**Note:** Hardware brightness (APA102/SK9822) is **global** for all LEDs in the strip. Set via `setHardwareBrightness(value)`. The `setPixel(r,g,b,w)` overload returns `false` on SPI strips (no RGBW support). Per-pixel brightness control use software brightness via Segment API.

### Important Notes

**Software limiting does NOT replace proper hardware design!**

**You MUST still:**
- [x] Use adequate power supply (calculate: LEDs × 60mA minimum)
- [x] Use proper gauge wiring (5V: 18AWG for <2m, 16AWG for >2m)
- [x] Inject power every 50-100 LEDs for long strips
- [x] Add 1000µF capacitor near LED strip power input
- [x] Add 470Ω resistor on data line
- [x] Use fuse/circuit breaker for safety

**Software limiting:**
- [x] Prevents overload from code/effects
- [x] Protects against unexpected full-brightness scenarios
- [x] Allows headroom for animations/transitions
- [ ] Does NOT protect against hardware shorts
- [ ] Does NOT compensate for inadequate wiring
- [ ] Does NOT eliminate need for proper PSU sizing

### Performance Impact

Current calculation overhead:
- **Per pixel:** ~5-10 CPU cycles
- **100 LEDs:** ~0.05ms on RP2040 @ 133MHz
- **500 LEDs:** ~0.25ms on RP2040 @ 133MHz

**Recommendation:** Enable power management always - the safety benefit far outweighs the minimal performance cost.

---

## Human Centric Lighting (HCL)

**Human Centric Lighting** dynamically adjusts the color temperature of RGBCCT LEDs throughout the day to support natural circadian rhythms.

### HCL Overview

HCL automatically transitions between warm (2700K - relaxing) and cool (6500K - activating) white tones based on time of day or sun position:

- **Morning:** Cool white (5000-6500K) - energizing, focus
- **Midday:** Neutral white (4000-5000K) - productive
- **Evening:** Warm white (2700-3500K) - relaxing, wind-down

**Benefits:**
- Improved sleep quality (warm evening light supports melatonin production)
- Better concentration (cool daytime light enhances alertness)
- Natural circadian rhythm support
- Reduces eye strain and headaches

### HCL Modes

Each segment can independently configure its HCL behavior:

```cpp
enum class HclMode : uint8_t {
    Disabled = 0,   // HCL disabled for this segment
    Global = 1,     // Use global HCL settings (shared manager)
    Custom = 2      // Segment-specific HCL settings
};
```

| Mode | Description | Use Case |
|------|-------------|----------|
| **Disabled (0)** | No HCL processing | RGB-only LEDs, static installations |
| **Global (1)** | Share global HCL manager | Multiple segments with same schedule |
| **Custom (2)** | Independent HCL curve | Different rooms, different schedules |

### HCL Configuration

#### Global HCL (Recommended)

All segments with `HclMode::Global` share one HCL manager:

```cpp
void setup() {
    NeoPixelManager* mgr = neoPixelModule.getManager();
    
    // Configure global HCL
    HclConfig globalConfig;
    globalConfig.mode = HclMode::Global;
    globalConfig.curveType = HclCurveType::FixedTime;
    
    // Time-based curve: 6am-10pm, 2700K-6500K
    globalConfig.startHour = 6;
    globalConfig.startMinute = 0;
    globalConfig.endHour = 22;
    globalConfig.endMinute = 0;
    globalConfig.minKelvin = 2700;
    globalConfig.maxKelvin = 6500;
    globalConfig.slewRateKelvinPerHour = 200;  // Smooth 200K/hour transitions
    
    mgr->setGlobalHclConfig(globalConfig);
    
    // Segments use global HCL
    auto seg1 = mgr->addVirtualStrip(...)->addSegment(0, 50);
    seg1->setHclMode(HclMode::Global);  // Uses global settings
    
    auto seg2 = mgr->addVirtualStrip(...)->addSegment(0, 30);
    seg2->setHclMode(HclMode::Global);  // Shares same HCL manager
}
```

#### Per-Segment Custom HCL

Each segment can have independent HCL settings:

```cpp
void setup() {
    auto segment = mgr->addVirtualStrip(...)->addSegment(0, 100);
    
    // Custom HCL for THIS segment only
    HclConfig customConfig;
    customConfig.mode = HclMode::Custom;
    customConfig.curveType = HclCurveType::SunPosition;
    
    // Sun-based curve with offsets
    customConfig.sunriseOffsetMinutes = -30;  // Start 30min before sunrise
    customConfig.sunsetOffsetMinutes = 30;    // End 30min after sunset
    customConfig.minKelvin = 2700;
    customConfig.maxKelvin = 6000;
    customConfig.latitude = 52.52f;           // Berlin
    customConfig.longitude = 13.40f;
    
    segment->setHclConfig(customConfig);
}
```

### HCL Curve Types

#### 1. Fixed Time Curve

Uses configured start/end times with linear interpolation:

```cpp
HclConfig config;
config.curveType = HclCurveType::FixedTime;
config.startHour = 7;       // 07:00 - transition starts
config.startMinute = 0;
config.endHour = 21;        // 21:00 - transition ends
config.endMinute = 0;
config.minKelvin = 2700;    // Warm white (night)
config.maxKelvin = 6500;    // Cool white (day)
```

**Timeline Example (07:00-21:00):**
```
Time    | 06:00 | 07:00 | 14:00 | 21:00 | 22:00
Kelvin  | 2700  | 2700→ | 4600  | →6500 | 6500
        | Night | Rise  | Noon  | Set   | Night
```

#### 2. Sun Position Curve

Follows actual sunrise/sunset times with configurable offsets:

```cpp
HclConfig config;
config.curveType = HclCurveType::SunPosition;
config.latitude = 52.52f;                  // Your location
config.longitude = 13.40f;
config.sunriseOffsetMinutes = -30;         // Start 30min before sunrise
config.sunsetOffsetMinutes = 30;           // End 30min after sunset
config.minKelvin = 2700;
config.maxKelvin = 6000;
```

**Automatic Adaptation:**
- Adjusts daily based on actual sunrise/sunset times
- Supports northern/southern hemispheres
- Accounts for seasonal changes
- Offsets allow customization (early birds, late sleepers)

#### 3. Manual Control

Override with fixed Kelvin value via KO (Communication Object):

```cpp
HclConfig config;
config.curveType = HclCurveType::Manual;

// Later: Set via KO or API
segment->getHclManager()->setManualKelvin(4000);  // 4000K neutral white
```

### HCL API Usage

#### Basic Setup

```cpp
// Example: Living room with sun-based HCL
void setupLivingRoom() {
    auto segment = mgr->addVirtualStrip(strip, 0, 100)->addSegment(0, 100);
    
    HclConfig config;
    config.mode = HclMode::Custom;
    config.curveType = HclCurveType::SunPosition;
    config.latitude = 48.8566f;   // Paris
    config.longitude = 2.3522f;
    config.minKelvin = 2700;
    config.maxKelvin = 6000;
    config.slewRateKelvinPerHour = 150;  // 150K/hour smooth transitions
    
    segment->setHclConfig(config);
}
```

#### Runtime Control

```cpp
// Get current HCL state
HclManager* hcl = segment->getHclManager();
if (hcl && hcl->isActive()) {
    uint16_t currentKelvin = hcl->getCurrentKelvin();
    Serial.printf("Current color temperature: %dK\n", currentKelvin);
}

// Change mode at runtime
segment->setHclMode(HclMode::Disabled);  // Turn off HCL
segment->setHclMode(HclMode::Global);    // Switch to global

// Manual override
hcl->setManualKelvin(3500);  // Override to 3500K
```

#### Advanced: Apply Mode

Control which colors are affected by HCL:

```cpp
enum class HclApplyMode : uint8_t {
    AllColors = 0,      // Apply to all effects/colors
    WhiteOnly = 1,      // Only white channel (preserve RGB)
    EffectsOnly = 2     // Only effect-generated colors
};

HclConfig config;
config.applyMode = HclApplyMode::WhiteOnly;  // Only adjust W/WW/CW channels
```

### HCL Color Temperature Calculation

The library automatically calculates RGB+WW+CW values from Kelvin temperature:

**Kelvin → RGB Conversion (Approximation):**
```
2700K: RGB(255, 169, 87)  - Warm white (candlelight)
3500K: RGB(255, 208, 153) - Soft white
4000K: RGB(255, 229, 195) - Neutral white
5000K: RGB(255, 244, 229) - Cool white (daylight)
6500K: RGB(255, 254, 250) - Very cool (north sky)
```

**RGBCCT 5-Channel Mixing:**
- RGB channels provide color
- WW (Warm White) channel adds warmth
- CW (Cool White) channel adds coolness
- Intelligent mixing balances all 5 channels for target Kelvin

### HCL Loop Integration

**IMPORTANT:** Call `segment->updateHcl()` in your main loop:

```cpp
void loop() {
    static uint32_t lastUpdate = 0;
    uint32_t now = millis();
    uint32_t deltaTime = now - lastUpdate;
    lastUpdate = now;
    
    // Update all segments with HCL
    for (auto segment : mgr->getAllSegments()) {
        segment->updateHcl(deltaTime);  // Processes HCL curve + slew rate
    }
    
    // Normal update
    mgr->update(deltaTime);
}
```

**Alternative:** If using `NeoPixelModule`, HCL is automatically updated in the module's `loop()`.

### HCL Best Practices

1. **Use Global HCL** for multiple segments in the same room (reduces memory)
2. **Slew Rate 100-200 K/hour** prevents noticeable color shifts
3. **Sun Position Mode** for automatic seasonal adjustment
4. **Offsets -30/+30 min** allow personal preference tuning
5. **Test with Manual Mode** first to find preferred Kelvin ranges
6. **RGBCCT LEDs required** - HCL needs warm+cool white channels

### HCL Example Scenarios

#### Scenario 1: Office (Productivity Focus)

```cpp
HclConfig office;
office.curveType = HclCurveType::FixedTime;
office.startHour = 8;       // Work starts 08:00
office.endHour = 18;        // Work ends 18:00
office.minKelvin = 5000;    // Cool white all day
office.maxKelvin = 6500;    // Very cool midday peak
```

#### Scenario 2: Bedroom (Sleep Support)

```cpp
HclConfig bedroom;
bedroom.curveType = HclCurveType::SunPosition;
bedroom.sunriseOffsetMinutes = 0;   // Natural wake-up
bedroom.sunsetOffsetMinutes = 60;   // Warm up 1h after sunset
bedroom.minKelvin = 2200;           // Very warm (candle-like)
bedroom.maxKelvin = 4000;           // Neutral (not too bright)
```

#### Scenario 3: Living Room (Adaptive)

```cpp
HclConfig living;
living.curveType = HclCurveType::SunPosition;
living.latitude = 51.5074f;         // London
living.longitude = -0.1278f;
living.sunriseOffsetMinutes = -15;  // Gentle morning start
living.sunsetOffsetMinutes = 30;    // Extend daylight feeling
living.minKelvin = 2700;            // Warm evenings
living.maxKelvin = 5500;            // Bright daytime
living.slewRateKelvinPerHour = 120; // Smooth transitions
```

---

---

## TODO / Roadmap

### Hardware-SPI Pin Configuration

**Status:** Open
**Priority:** Medium  
**Files:** `lib/OFM-NeoPixel/src/hal/HW_NeoPixel_SPI.cpp` (Lines 80-104)

Currently, Hardware-SPI pins are **hardcoded** platform defaults. This works for basic usage but should be integrated with **OpenKNX HardwareConfig** for production deployments.

**Current Behavior:**
- **RP2040/RP2350:** Uses SPI0 (GP2/GP3) or SPI1 (GP10/GP11) based on `selectSPI()`
- **ESP32:** Uses VSPI (GPIO18/23) or HSPI (GPIO13/14) defaults
- **OAM-NeoPixel:** Already uses PIO-SPI with explicit pins from ETS (not affected)


**Implementation Plan:**
1. Extend `OGM-HardwareConfig` with SPI pin definitions
2. Modify `HW_NeoPixel_SPI` constructor to query HardwareConfig

**Benefits:**
- Hardware-agnostic firmware builds
- Board-specific pin assignments in config

---

## Contributing

Contributions are welcome! Please:

1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Submit a pull request

### Development Guidelines

- Follow existing code style
- Add documentation for new features
- Test on target hardware (RP2040/RP2350/ESP32)
- Update relevant documentation files

---

## License

GNU General Public License v3.0

See [LICENSE](LICENSE) file for details.

---

## Credits

**Author:** Erkan Çolak  
**Project:** OpenKNX  
**Repository:** https://github.com/OpenKNX/OFM-NeoPixel

Special thanks to the OpenKNX community and contributors.
