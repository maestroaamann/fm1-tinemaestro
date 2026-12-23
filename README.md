# TineMaestro — Electromechanical Clavinet D6, Rhodes, Wurlitzer 200A & CP-80 for M-VAVE FM-1

**TineMaestro** (`FM-1_74`) is a six-voice physical-modeling electromechanical keyboard synthesizer for the **M-VAVE FM-1**, crafted by **Maestro Aamann**. Built around five dedicated acoustic/electromagnetic models — led by an obsessive **Hohner Clavinet D6** dual-pickup waveguide engine.

![TineMaestro Clavinet D6 Home Screen](docs/img/screen-home.png)

## Five Dedicated Electromechanical Physics Engines

1. **`CLAV D6` — Hohner Clavinet D6 (Dual-Pickup Physical Waveguide)**
   - True fractional-delay waveguide string with **exact dual magnetic pickup standing-wave comb filtering** (`A-B OUT` hollow funk quack, `A+B IN` fat woody punch, `A BRG` bridge snap, and `B NECK` warm acoustic body).
   - Velocity-sculpted **tangent-on-anvil** strike transient, 1st-order wound-wire **stiffness dispersion**, continuous physical **Yarn Mute Bar** (constant-group-delay FIR loop damping — dead in tune at every mute position), authentic **4-way Rocker EQ** (`BRILL`, `TREB`, `MED`, `SOFT`, `DYNO`, `FLAT`), and **mechanical key-off clack + yarn-damper release mutter**.
2. **`RHODES I` — Fender Rhodes Mk I Suitcase 73**
   - Singing tonebar fundamental with velocity-driven **asymmetric single-pole magnetic pickup bark** (warm bell sine at soft touch, snarling even/odd growl when digging in), cantilevered `6.27x`/`11.55x` bell-tine resonators, felt hammer knock, and **bipolar stereo Suitcase Auto-Pan**.
3. **`RHODES II` — Rhodes Mk II & Dyno-My-Piano**
   - Crisp neoprene hammer strike, sparkling crystalline bell tines, and classic mid-scooped Dyno studio sheen.
4. **`WURLI 200` — Wurlitzer 200A**
   - Nonlinear **electrostatic capacitive inverse-gap reed physics** (`V ≈ x + a·x² + a²·x³`) for unmistakable reedy bark, punchy sustain, and classic **mono optical vibrato**.
5. **`CP-80` — Yamaha CP-80 Electric Grand**
   - Dual-string piezo-bridge waveguide with steel-wire dispersion and hard felt hammer bite.

## Vintage Pedalboard & Preamp Chain
- **Mu-Tron III Envelope Auto-Wah** (velocity + aftertouch/mod-wheel resonant sweep)
- **4-Stage Optical Phaser** (Phase 90 / Small Stone style)
- **Suitcase Stereo Auto-Pan / Wurlitzer Optical Tremolo**
- **Warm Tube/Transistor Combo Drive**, **CE-1/Dyno Chorus**, and **Unity-Gain Spring/Room/Hall Reverb**
- **56 Studio Presets (`P00`–`P55`)** — led by **16 Hohner Clavinet D6** voices — plus **64 Persistent User Slots (`U00`–`U63`)**.

## Controls

| Control | Function |
|---|---|
| `PRESET` encoder | Browse `P00`–`P55` (Factory) & `U00`–`U63` (User) |
| `ALGO` encoder | On Clavinet HOME: cycles D6 **Pickups** (`A-B`, `A+B`, `A`, `B`); elsewhere cycles the **5 Models** |
| `K1`–`K4` on `HOME` | Clav: `1 BRK`, `2 MUT`, `3 WAH`, `4 PHS` · Tines/Grand: `1 BRK`, `2 TIN`, `3 WAH`, `4 TRM` |
| `EDIT` | Toggle `CLAV/MECH` (`MODEL`, `PICKUP`, `ROCKER`, `CLACK`) & `STRING` (`MUTE`, `DECAY`, `HAMMER`, `STIFF`) |
| `SEL` | Toggle `TONE/EQ` (`BARK`, `TINE`, `BASS`, `TREBLE`) & `WAH/AMP` (`AUTOWAH`, `SENS`, `RESO`, `DRIVE`) |
| `ENV` / `LFO` | `TREM/PHS` (`TREM MODE`, `DEPTH`, `SPEED`, `PHASER`) |
| `FX` | Toggle `MOD FX` (`PHS SPD`, `CHORUS`, `MIX`, `STEREO`) & `SPACE` (`REVERB`, `MIX`, `SIZE`, `VOL`) |
| `SAVE` | Store edited patch into User slots `U00`–`U63` |
| `PLAY` / `ARP` / `SEQ` | Built-in funk Clavinet / EP demo · Compare original vs edited · Toggle Factory/User bank |

## Screenshots

| Clavinet D6 (Home) | Rhodes Suitcase 73 | Clavinet Mech Page | Store User Slot |
|---|---|---|---|
| ![Clavinet Home](docs/img/screen-home.png) | ![Rhodes Suitcase](docs/img/screen-rhodes.png) | ![Mech](docs/img/screen-mech.png) | ![Save](docs/img/screen-save.png) |

## Building from Source

```bash
./build.sh --release 1.0.0
```

Releases are built and attested automatically via `zvenson/fm1-build@v2`. Licensed under **MPL-2.0**.
