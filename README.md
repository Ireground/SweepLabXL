# SweepLabXL

The "I have a few minutes" transition synth (VST3 instrument), between SweepLab (quick) and PlugRack (rabbit hole):
- **Four lanes side by side**: Osc 1, Osc 2, Noise 1, Noise 2, each with its own filter underneath
- **Mini mixer**: level, on/off and a meter for every lane in one strip
- **Copy / paste lanes**: right-click a lane title (e.g. copy Osc 1, paste into Osc 2, then change the pitch for a layered fifth)
- **One LFO per module**, **4 macros + Master** with Rise / Fall delays, **Auto-run**, Live/Render oversampling, just like SweepLab
- **24 factory presets** and it **loads SweepLab presets** (.sweeplab) into lanes 1

## Lanes
- **Osc lanes**: SuperOsc (supersaw / square, up to 16 voices, ±48 st pitch, Shift + drag = octaves).
- **Noise lanes**: white, pink or brown noise, with stereo width.
- **Filters**: Moog Ladder, Sallen-Key, State Variable, Acid or Scream, at 6 / 12 / 24 dB, with anti-aliased drive and Mix.
- Both lanes 2 start switched off.
- Every lane plays only while MIDI notes are held.

## Skins
**Theme** (top right) switches between Midnight, Silver, Graphite and Simple, with brightness, accent colour, background tint and tint strength for each skin. The choice is shared with the other Ireground plugins.

## Copy / paste
- Right-click a lane's title, or its filter's title, then choose **Copy**.
- On another lane of the same kind, choose **Paste**. **Paste with macro assignments** also copies which macros move that lane.
- The clipboard is shared by every SweepLabXL in the project, so you can copy between tracks.

## Macros and Master
- Right-click any knob, then **Assign to Macro**. Drag the start (hollow) and end (filled) handles in the macro's list.
- **Follow** + **Rise / Fall** delays stagger the macros behind the Master. **Reverse fall** makes the last one in leave first.
- **Auto-run**: **First note** starts the Master sweep with the first note. **Trigger note (C-1)** uses MIDI note 0, which never sounds. **Length** and **Release** set the rest.

## Presets
**Init**, plus:
- **Risers**: Layered Riser, Classic Riser (SweepLab), Layered Riser (auto-run 8 bars), Octave Stack, Supersaw Wall, Noise Riser, Acid Scream Riser, Tension Fifths
- **Downers**: Classic Downer (SweepLab), Octave-Split Downer, Power Down, Noise Fall
- **Whooshes and Sweeps**: Two-Noise Whoosh, Fly-by, Band-pass Sweep, Reverse Swell
- **Wobbles**: Wobble Build, Stereo Wobble Pair, Pan Spinner
- **FX**: Siren, Laser Drop (auto-run 1/2 bar), Pad Bloom, Tremolo Build

**Load preset…** opens `.sweeplabxl` and `.sweeplab` files. **Save preset as…** opens a normal Save As window.

## Oversampling and aliasing
Off / 2x / 4x / 8x, set separately for Live and for Render (defaults 2x / 8x).

Anti-aliasing:
- Band-limited oscillators (PolyBLEP).
- ADAA drive with an ultrasonic pre-filter in front of it.
- No hidden saturation on the clean path.

Measured at 8x:
- 5 kHz sine at -3 dB with 24 dB of drive: about -74 dB (Acid -68 dB).
- 5 kHz driven saw: -84 dB.

## Build
GitHub Actions builds the Windows VST3 on every push and publishes it as the `latest` release (for PluginUpdater).
