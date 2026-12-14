# OFM-NeoPixel — Effects Reference

This reference describes all 42 available light effects (numbers 0–41) in plain language.
It is aimed at end users without programming knowledge. For each effect you get:

- **What you see** — the visual result in one or two sentences.
- **Dimension** — whether the effect runs on a strip (1D), on a matrix (2D),
  or on both.
- **Options** — every adjustable value with an explanation. For selection fields
  (dropdowns), each choice is explained in plain text.

Notes:

- **Speed** always means: low value = slow, high value = fast.
- **Hue** is a color value from 0–255 (0 = red, approx. 85 = green, approx. 170 = blue).
- Effects render at full level; the segment brightness dims them. An **Intensity** option (Lightning, Candle,
  Aurora 2D) belongs to that effect only.
- A **switch** (On/Off) turns a function on or off.
- Most effects use the base color configured in the segment; if it is
  black (all channels 0), many effects automatically produce rainbow colors.

## Effect numbers and leaving effects out of a build

- **Stable numbers:** the number in each heading below is the position of the effect in
  `EffectPool::getEffectByIndex()` (`src/effects/EffectPool.cpp`). New effects are appended; no number moves, also
  when a build leaves an effect out. Applications store these numbers (ETS, KO values, scenes, cues).
- **Build flags** (`-D` in the build flags of the application):
  - `NEOPIXEL_DISABLE_<X>` leaves out one effect (e.g. `NEOPIXEL_DISABLE_FIRE`); every effect except Solid has
    exactly one such flag, and its getter, instance and include are guarded by it.
  - `NEOPIXEL_MINIMAL_EFFECTS` leaves out the 20 extended effects (Fire, Theater Chase, Sparkle, Breathing, Strobe,
    Comet, Noise, Palette, Lightning, Gradient, Candle, Twinklefox, Fireworks, Pacifica, Bouncing Balls, Fireflies,
    Sunrise, Lava Lamp, Snowfall, Starry Sky).
  - `NEOPIXEL_DISABLE_2D` sets the flags of the 14 effects without `DIM_1D` in `getCapabilities()` (scroll text 19,
    20–32) in `EffectPool.h`.
- **Fallback:** `getEffectByIndex(n)` returns `nullptr` for a left-out effect; `EffectPool::getEffectOrSolid(n)`
  returns Solid instead (`nullptr` only for `n >= getEffectCount()`). The Effektmanager uses it for cues, the
  console for `neo effect set <seg> <number>`. Solid (0) cannot be left out.
- **OAM-NeoPixel:** the flags per target, the product effect groups (`NEOPIXEL_DISABLE_GROUP_<NAME>`) and the ETS
  check of the selected hardware are described in OAM-NeoPixel `doc/Effect-Flags.md`.

---

## 0 – Solid

**What you see:** A continuously lit surface in the configured color — calm, static light with no movement.
**Dimension:** 1D (on a matrix all LEDs light the same).

No additional options. Color and brightness are set via the general segment settings.

---

## 1 – Wipe

**What you see:** A color wipes across the strip and fills it step by step — like a brush stroke from one side to the other.
**Dimension:** 1D (on a matrix along the LED order; **Top to bottom** and **Bottom to top** wipe row by row).

| Option | Meaning |
|--------|---------|
| Speed | How fast the wipe runs. |
| Direction | Which direction the wipe comes from: **Left to right**, **Right to left**, **Top to bottom**, **Bottom to top** (row by row on a 2D matrix, left to right on 1D/3D), **Center to edges** or **Edges to center**. |

---

## 2 – Rainbow

**What you see:** A flowing rainbow that travels across the strip.
**Dimension:** 1D (on a matrix along the LED order).

| Option | Meaning |
|--------|---------|
| Speed | How fast the rainbow travels. |
| Delta | Color distance between the LEDs (only in "Rainbow" mode). Higher value = more colors visible at once. |
| Saturation | Color intensity (0 = white/pale, 255 = vivid colors). |
| Density | Number of complete rainbows across the strip (only in "Cycle" mode, 1–10). |
| Mode | **Rainbow (Delta)** — color distance is controlled via "Delta". **Cycle (Density)** — fixed number of rainbows via "Density". |

---

## 3 – Pride2015

**What you see:** Softly undulating, rich rainbow colors that slowly shift in brightness and hue — very lively and colorful.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the color waves move. |

---

## 4 – Juggle

**What you see:** Several colored light dots swing back and forth and cross over one another, as if balls were being juggled.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the dots swing. |
| Dot count | How many juggling dots are shown (1–16). |
| Fade rate | How fast the trails of the dots fade. |
| Hue offset | Shifts the colors of all dots. |

---

## 5 – BPM

**What you see:** A pulsing color pattern that beats in time — like a music visualization with a beat.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| BPM | Speed in "beats per minute" — how fast the pulsing is. |
| Hue | Base color of the pulsing wave. |

---

## 6 – Cylon

**What you see:** A glowing eye travels back and forth, dragging a fading trail behind it — the classic "KITT/Cylon" effect.
**Dimension:** 1D and 2D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the eye travels (0 = automatic). |
| Hue | Color of the eye. |
| Eye size | How many LEDs wide the eye is (1–20). |
| Trail speed | How fast the trail fades (low = long trail, high = short trail). |
| Direction (2D only) | **Horizontal** — the eye travels left/right. **Vertical** — it travels up/down. |
| Mode | **Larson** — classic back-and-forth. **Center to edges** — two mirrored eyes run from the center outward and back (gate effect). |

---

## 7 – Test (Channel test)

**What you see:** An automatic run-through of individual colors and mixes to check whether all color channels of the strip work correctly.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Phase duration | How long each test phase is shown (in seconds, 1–60). |
| Mode | **RGBW** — 8-phase test for 4-channel strips (red, green, blue, white). **RGB+CCT** — 10-phase test for 5-channel strips (red, green, blue, warm white, cool white). |

---

## 8 – Fire

**What you see:** A realistically flickering fire with rising, glowing flames.
**Dimension:** 1D and 2D.

| Option | Meaning |
|--------|---------|
| Speed | Simulation steps: 128 = one step every 50 ms, 255 twice as fast, 64 half as fast; independent of the frame rate. |
| Cooling rate | How fast the fire cools down (higher = shorter flames). |
| Spark rate | How often new embers appear (higher = livelier fire). |
| Reverse direction | Switch: makes the fire burn downward instead of upward. |
| Blue fire mode | Switch: blue fire instead of orange. |

---

## 9 – Theater Chase

**What you see:** Running light dots with even spacing travel across the strip — like the chase lights on an old cinema marquee.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the dots run. |
| Spacing | Distance between the lit dots (1–10). |
| Dot size | How wide each light dot is (1–5). |
| Color mode | **Solid** — fixed color. **Rainbow** — the colors cycle through. |
| Color change speed | How fast the colors change in rainbow mode (1–20). |
| Bounce | **Loop** — the dots run around continuously. **Back and forth** — they swing back and forth (runway). |

---

## 10 – Sparkle

**What you see:** Randomly flashing sparks — depending on the mode, party-style flashing, gently twinkling like stars, or colorful confetti.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | Base tempo, i.e. how often new sparks appear. |
| Fade rate | How fast the sparks fade (for confetti, also the saturation). |
| Count/Density | Number of sparks (Sparkle) or density (Twinkle). |
| Probability | How likely a spark appears (50–200). |
| White only | Switch: white sparks only (Sparkle) or rainbow colors (Twinkle). |
| Burst | Switch: burst-style flashing (Sparkle) or random brightness (Twinkle). |
| Mode | **Sparkle** — fast, random sparks. **Twinkle** — softly fading-in-and-out stars. **Confetti** — colorful color dots that slowly fade. |

---

## 11 – Breathing

**What you see:** The light gently breathes in and out — it slowly brightens and dims again.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the breathing runs. |
| Min. brightness / Pulse width | Darkest point during breathing, or width of the pulse (depending on the waveform). |
| Curve / Gamma | How soft or hard the transition is (0 = linear, 255 = strongly emphasized). |
| Rainbow | Switch: the color cycles through during breathing. |
| Waveform | **Soft** — smooth inhale/exhale. **Hold at peak** — short pause at the brightest moment. **Pulse** — strong light pulse. **Sharp pulse** — pulse with a hard, abrupt onset. |

---

## 12 – Strobe

**What you see:** Fast, hard flashes of light like a strobe at a party.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | How fast it flashes. |
| On-time ratio | How long the light is on per flash (10–200 %). |
| Minimum brightness | Residual light during the off phases (0–100). |
| Random timing | Switch: irregular instead of even flashes. |
| Rainbow strobe | Switch: the flash color cycles through. |

---

## 13 – Comet

**What you see:** A moving light dot with a trail — depending on the mode, a comet, a meteor shower, or a gliding sine-wave dot.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the dot moves. |
| Fade rate / Meteor size | How fast the trail fades, or how large a meteor is. |
| Trail length / Dot size / Frequency | Trail length (Comet), dot size (Sinelon), or meteor frequency (Meteor). |
| Bounce / Random colors / Rainbow | Bounce mode (Comet), random colors (Meteor), or rainbow (Sinelon). |
| Rainbow / Multi-meteor / Bounce | Rainbow (Comet), multiple meteors (Meteor), or bounce mode (Sinelon). |
| Mode | **Comet** — a dot with a fading trail. **Meteor** — falling meteors. **Sinelon** — a dot that swings back and forth in a sine pattern. |

---

## 14 – Noise

**What you see:** Softly flowing, organic color gradients (Perlin noise) that slowly and irregularly change.
**Dimension:** 1D and 2D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the pattern changes over time. |
| Scale | How fine or coarse the noise pattern is. |
| Saturation | Color intensity. |
| Hue offset | Shifts the base color. |
| Color mode | **HSV color wheel** — full color palette from the noise. **Primary color** — only the configured base color, whose brightness comes from the noise. |

---

## 15 – Palette

**What you see:** Smoothly scrolling color gradients from one of four predefined color palettes.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the colors scroll. |
| Palette | Choice of color palette: **Rainbow**, **Heat** (black–red–yellow–white), **Ocean** (blue/turquoise tones), or **Forest** (green tones). |
| Blending | Switch: smooth color gradient (on) or hard color steps (off). |
| Spacing | Color distance between the LEDs (0 = automatic). |

---

## 16 – Lightning

**What you see:** Random lightning strikes with short, bright flashes and decay — like a thunderstorm.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | Frequency of the strikes (low = rare and dramatic, high = very frequent). |
| Width | Extent of a strike in LEDs (0 = automatic). |
| Decay time | How fast a strike fades again. |
| Hue | Color of the strikes. |
| Intensity | Maximum brightness of the strikes. |

---

## 17 – Gradient

**What you see:** A smooth color gradient from a start color to an end color across the strip, slowly moving.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the gradient moves. |
| Start hue | Color at the beginning of the gradient. |
| End hue | Color at the end of the gradient. |
| Saturation | Color intensity. |

---

## 18 – Candle

**What you see:** Warmly flickering candlelight. With one zone everything flickers together; with multiple zones several independent candle flames are created.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the flicker is (calm to nervous). |
| Intensity | How strongly the flicker swings (calm to wild). |
| Zones | Number of independent flames (1 = shared flicker, higher = multiple candles). |

---

## 19 – Scroll Text

**What you see:** A scrolling text that scrolls across the matrix.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the text scrolls. |
| Gap | Distance between the characters (in pixels). |
| Loop | Switch: play text once (off) or repeat endlessly (on). |
| Text | The text to display (up to 14 characters in ETS, up to 240 via communication object). |
| Font | Character size: **5x7** (default), **4x6** or **3x5** (smallest). |

---

## 20 – Clock 2D

**What you see:** A clock on the matrix — as digital digits or as a binary representation, optionally with the date.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Display mode | **Digital** — digits. **Binary BCD columns** — binary columns. **Binary rows** — binary rows. **Auto-switch (BCD)** — alternates digital/binary (columns). **Auto-switch (rows)** — alternates digital/binary (rows). |
| Show seconds | Switch: time as HH:MM (off) or HH:MM:SS (on). |
| Blink colon | Switch: colon permanently on (off) or blinking every second (on). |
| Time hue | Color of the digits. |
| Date display | **Off** — no date. **Time/date alternation** — alternates between time and date. **Date only** — shows only the date. |
| Date format | **DD.MM.** , **DD.MM.YY** or **WD DD.MM.** (with weekday). |
| Date hue | Separate color for the date (0 = same color as the time). |
| Alternation interval | How often the display alternates (2–30 seconds). |
| Scroll speed | Tempo when the content is wider than the matrix (0 = static). |
| Font | Character size: **5x7**, **4x6** or **3x5**. |

---

## 21 – Snake 2D

**What you see:** The classic Snake game runs on its own on the matrix: the snake eats food, grows and gets faster (twice as fast at half full). It keeps its tail reachable, so it does not trap itself; after one step per cell without food it heads straight for the food.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the snake moves. |
| Head hue | Color of the snake's head. |
| Body mode | **Solid** — fixed body hue. **Rainbow** — the body shows a rainbow. **Gradient** — color gradient along the body. |
| Body hue | Color of the body (for "Solid"/"Gradient"). |

---

## 22 – Matrix 2D

**What you see:** Falling "digital rain" like in the movie Matrix — columns of glowing characters trickling downward.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | How fast the rain falls. |
| Density | How many columns are active at the same time (as a percentage). |
| Palette | Color of the rain: **Green** (classic), **Gold** or **Mixed**. |
| Glitch | Switch: occasional white interference flashes. |

---

## 23 – Tetris 2D

**What you see:** The classic Tetris runs on the matrix — falling pieces, full rows are cleared. On request, the game plays itself.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | Falling speed of the pieces (low = slow, high = fast). |
| Background brightness | Brightness of the background grid (0 = off, max. 64). |
| Ghost piece | Switch: shows where the piece would land. |
| Color mode | **Shape color** — each piece shape has its own color. **Random** — random colors. **Rainbow** — rainbow colors. |
| Flash rows | Switch: full rows flash before being cleared. |
| Self-play (Auto) | **Off (manual)** — no self-play. **Beginner**, **Normal** or **Pro** — the built-in AI plays by itself, with increasing skill. |

---

## 24 – TRON

**What you see:** A neon-colored grid with moving scan lines in TRON style.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | Tempo of the scan lines. |
| Hue | Neon color. |
| Grid spacing | Distance between the grid lines (2–12). |
| Glow | Strength of the glow effect. |

---

## 25 – Starfield Warp

**What you see:** A starfield flying toward the viewer — like a warp tunnel in space.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | Warp speed of the stars. |
| Density | Number of stars (as a percentage, 10–100). |
| Color mode | **White**, **Cyan** or **Rainbow**. |
| Warp pulse | Switch: periodic speed boost. |

---

## 26 – Plasma Nebula

**What you see:** A multi-layered, undulating plasma nebula animation with flowing colors.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | Tempo of the nebula movement. |
| Saturation | Color intensity (pale to vivid). |
| Contrast | Brightness difference between the nebula layers. |
| Palette shift | Shifts the hue of the palette. |

---

## 27 – UFO Swarm

**What you see:** Several UFOs fly across the matrix, optionally with a tractor beam.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | Flight speed of the UFOs. |
| Count | Number of UFOs in the swarm (1–8). |
| Hue | Color of the UFO lights. |
| Beam | Switch: show tractor beam (on) or hide it (off). |

---

## 28 – Game of Life 2D

**What you see:** Conway's "Game of Life" — cells are born, survive and die according to fixed rules. If the pattern dies out or freezes, it restarts automatically.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | Tempo of the generations. |
| Hue | Base color of the living cells. |
| Color mode | **Solid** — a single color. **Age heat** — color changes the longer a cell lives. **Position rainbow** — rainbow based on position. |
| Start density | How full the initial population is (as a percentage, 5–95). |

---

## 29 – DNA 2D

**What you see:** A rotating DNA double helix: two counter-running wave strands with cross connections (rungs).
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | Rotation speed of the helix. |
| Hue | Base color of strand A (strand B is the complementary color). |
| Turns | Number of helix turns across the width (1–32). |
| Rung spacing | One rung every N columns (0 = no rungs). |

---

## 30 – Aurora 2D

**What you see:** Softly flowing curtains of light like an aurora (northern lights).
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | Drift speed of the light curtains. |
| Hue | Base color (96 = green, the typical aurora). |
| Detail depth | Spatial detail depth / wave density (1–64). |
| Intensity | Maximum brightness. |

---

## 31 – Lissajous 2D

**What you see:** An animated Lissajous figure (oscillation pattern) with drifting phase and an afterglow trail.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | Drift speed of the phase. |
| Hue | Base color of the curve. |
| Horizontal frequency | Horizontal oscillation frequency (1–16). |
| Vertical frequency | Vertical oscillation frequency (1–16). |

---

## 32 – Metaballs 2D

**What you see:** Organic, droplet-like "blobs" that drift across the matrix, merging and splitting as they approach each other — like a lava lamp.
**Dimension:** 2D.

| Option | Meaning |
|--------|---------|
| Speed | Movement speed of the blobs. |
| Hue | Base color. |
| Blob count | Number of blobs (2–6). |
| Contrast | Field contrast / edge sharpness of the blobs. |

---

## 33 – Twinklefox

**What you see:** Independent points of light slowly fade in and out, like fairy lights.
**Dimension:** 1D.

| Option | Meaning |
|--------|---------|
| Speed | Speed of fading in and out. |
| Density | Share of active twinkle cycles (0 = none, 255 = all). |
| Palette | **Primary colour (RGB)** – the segment colour. **Fairy lights** – warm amber to warm white tones. **Holiday** – red, green, blue and orange. **Warm white** – uses the white channel when present. |
| Background level | Brightness between the twinkles (0 = dark). |

---

## 34 – Fireworks

**What you see:** Rockets rise and burst into sparks that fly apart, sink and burn out. On a matrix the sparks spread over the neighbouring columns. With a white channel the rocket head, the flash and the white-hot sparks use it.
**Dimension:** 1D and 2D.

| Option | Meaning |
|--------|---------|
| Speed | Time scale (128 = real time, 255 ≈ double speed). |
| Rockets at once | Rockets in the air at the same time (1–8). |
| Sparks per rocket | Sparks per burst (8–48). |
| Colour mode | **Colourful** – one colour per burst. **Primary colour** – the segment colour with its white channels. **Gold** – golden sparks. **Multicoloured** – every spark its own colour. |
| Reverse direction | Rockets start at the other end. |

---

## 35 – Pacifica

**What you see:** Calm ocean waves: four layered wave fields in blue and turquoise with white crests. On a matrix the waves also run across the columns. With a white channel the crests use it.
**Dimension:** 1D and 2D.

| Option | Meaning |
|--------|---------|
| Speed | Time scale (128 = real time, 255 ≈ double speed). |
| Wave size | Length of the waves (larger = longer waves; below 128 the shortest waves keep at least 2 LEDs). |
| Foam | Amount of white crests (0 = none). |
| Colour mode | **Pacific** – blue and turquoise. **Lagoon** – turquoise and green. **Primary colour** – waves in the segment colour with its white channels. |

---

## 36 – Bouncing Balls

**What you see:** Balls bounce with gravity and lose height at every impact, then start again. On a matrix every column has its own balls, on a strip they bounce along the strip.
**Dimension:** 1D and 2D.

| Option | Meaning |
|--------|---------|
| Speed | Time scale (128 = real time, 255 ≈ double speed). |
| Balls per column | Number of balls per column or on the strip (1–8). |
| Ball size (LEDs) | Length of a ball in LEDs (1–16). |
| Colour mode | **Colourful** – every ball its own colour. **Primary colour** – the segment colour with its white channels. **Colour per launch** – a new colour at every start. |
| Reverse direction | Floor at the other end of the strip or column. |

---

## 37 – Fireflies

**What you see:** Fireflies glow up, fade out and appear again a little further on. Each one stays in its part of the column, so they spread over the whole matrix. In yellow-green the core glows brighter with a white channel.
**Dimension:** 1D and 2D.

| Option | Meaning |
|--------|---------|
| Speed | Time scale (128 = real time, 255 ≈ double speed). |
| Count | Fireflies on the whole area (1–64). |
| Glow size | Radius of the glow in LEDs (1–8). |
| Colour mode | **Yellow-green** – like real fireflies. **Primary colour** – the segment colour with its white channels. **Warm white**. **Colourful** – one colour per flash. |

---

## 38 – Sunrise

**What you see:** The sky turns from night through dawn into warm daylight while the sun rises in the middle of the matrix. The sequence starts when the segment is switched on or the effect is selected. With a white channel it ends in warm white.
**Dimension:** 1D and 2D.

| Option | Meaning |
|--------|---------|
| Duration (minutes) | Minutes from night to day (1–120). |
| Sequence | **Sunrise** – ends bright. **Sunset** – ends dark. **Endless** – rise, day (half the duration), set and night (half the duration) in turn. |
| Show sun | Draw the sun disc in the middle. |
| Reverse direction | Horizon at the other end of the strip or column. |

Sunrise has no speed option: the duration sets the pace, the effect time runs in real time. Sunrise and sunset hold the last picture; their effect time stops after 24.8 days, so it never wraps and the sequence does not restart on its own. In an effect chain all devices need the same duration and sequence: the master sends its effect time, not these settings.

---

## 39 – Lava Lamp

**What you see:** Soft blobs rise slowly and sink again, and where they meet they flow into each other. Every column has its own blobs; on a tall narrow matrix a blob reaches the neighbour columns only a little. With a white channel the core of the blobs glows in white.
**Dimension:** 1D and 2D.

| Option | Meaning |
|--------|---------|
| Speed | Time scale (128 = real time, 255 ≈ double speed). |
| Blobs per column | Blobs in every column or on the strip (1–6). |
| Blob size | Size of the blobs relative to the height (base radius 3–13 % of the height, at most 85 LEDs). |
| Colour mode | **Lava** – orange blobs in dark red liquid. **Primary colour** – the segment colour with its white channels. **Ocean** – turquoise in blue. **Colourful** – each blob a slowly changing colour. |

---

## 40 – Snowfall

**What you see:** Snowflakes drift down every column, each at its own pace, and a glittering snow cover grows at the floor (up to 6 % of the height, complete after two minutes at speed 128). In white the snow glows in cool white with a white channel.
**Dimension:** 1D and 2D.

| Option | Meaning |
|--------|---------|
| Speed | Time scale (128 = real time, 255 ≈ double speed). |
| Density | Flakes per 100 LEDs of a column (1–32, at most 64 per column). |
| Colour mode | **White** – cool white channel, else from RGB. **Ice blue**. **Primary colour** – the segment colour with its white channels. |
| Snow cover | A snow cover grows at the floor. |
| Night sky | Level of a night-blue background (0 = dark). |
| Reverse direction | The snow falls towards the other end. |

---

## 41 – Starry Sky

**What you see:** Fixed stars twinkle softly, each with its own brightness and colour, and now and then a shooting star passes with a trail (along a column, diagonally on a wide matrix). With a white channel the stars use it, on RGB+CCT mixed warm and cool.
**Dimension:** 1D and 2D.

| Option | Meaning |
|--------|---------|
| Speed | Time scale (128 = real time, 255 ≈ double speed). |
| Star density | Stars per 100 LEDs (1–30). |
| Shooting stars per minute | Average shooting stars per minute (0 = none, up to 20). |
| Colour mode | **Natural** – white, bluish and warm stars. **Primary colour** – the segment colour with its white channels. **Colourful** – one colour per star. |
| Night sky | Level of a night-blue background (0 = dark). |

Effects 34–41 compute every frame from the effect time, so their picture does not depend
on the frame rate. They use the white channel of an RGBW strip, or warm and cool white together on an RGB+CCT strip,
for white light; on an RGB strip white is mixed from RGB.
A segment that spans an RGB strip mixes white from RGB, even when other strips of the device have a white channel.
A 3D segment shows them along the LED order. In an effect chain (Effektkette) each device computes only its own
columns; the master sends its effect time, so a slave with the same effect and the same effect parameters shows the
same picture. The telegram does not carry the effect parameters: set them the same on every device.

---

*Status: automatically generated from the effect descriptions. In case of
discrepancies, the settings in the ETS apply.*
