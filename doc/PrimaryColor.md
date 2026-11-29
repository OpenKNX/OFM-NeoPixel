# Primary colour mutations

`primaryKelvin` is an optional requested native-white target. Zero means no explicit target; it never describes the optical mixture of RGB and native white.

- `setPrimaryRGB(r,g,b,false)` retains both native channels and Kelvin. With `true`, it clears both native channels and Kelvin.
- `setPrimaryWhiteChannels(ww,cw)` changes only native channels and invalidates Kelvin. A caller may report their logical cold fraction, without describing it as a measured temperature.
- `setPrimaryWhiteLevel(sum)` scales the combined 0..510 white level, preserving the ratio and Kelvin through zero. Requests clip at the largest intensity that does not clip either channel. Cached ratios avoid cumulative rounding drift.
- `setPrimaryColor(r,g,b,ww,cw)` explicitly overwrites all primary components and invalidates Kelvin. Range ownership and Kelvin assignment remain with the application.

The legacy four-argument setter resets Kelvin and retains CW. New code should use the explicit operations above. Secondary colour, master brightness, effect brightness and HCL remain separate.

Scenes and cues provide full native channels; direct-state snapshots copy the full configuration. OAM flash retains Kelvin using its existing versioned extension. The legacy nine-byte cross-device sync transmits native channels but no Kelvin; receivers invalidate the explicit target and can derive a logical white mix. No wire-format change is made.

Host validation: compile `test/test_primary_color.cpp` with Segment.cpp and VirtualStrip.cpp using the OAM `test/Test-PrimaryColor.sh` harness.
