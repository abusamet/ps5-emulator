# Audio: Tempest 3D AudioTech

## Hardware recap

The PS5's Tempest Engine is a re-engineered AMD compute unit dedicated
to audio. It renders hundreds of sound sources into spatial (HRTF-based)
3D audio for headphones and TV, without loading the CPU. Games feed it
sound sources with 3D positions; the engine applies head-related transfer
functions (HRTFs) so a sound behind you actually sounds behind you.

## What exists today

`src/audio/audio.{h,cpp}`:

- **AudioMixer**: mixes any number of float sample channels into a
  stereo 48 kHz buffer (the PS5's native rate), with per-channel gain.
  Real, tested.
- **write_wav()**: writes the mixed buffer as 16-bit PCM WAV, so output
  can be verified by ear or inspection. Real, tested.
- **Spatializer**: positions a mono source in 3D space and returns
  stereo gains. The model is simple amplitude panning + distance
  attenuation — a placeholder for real HRTF convolution.
- **AudioBackend**: the interface a real output backend implements.
  `NullBackend` accepts and drops samples (headless runs and tests).

## What is missing (the real work)

1. **HRTF convolution.** The Tempest ships with 5 HRTF presets; the
   real effect needs measured head-related transfer functions convolved
   per source. That means: an HRTF dataset (public ones exist, e.g.
   CIPIC), an FFT-based convolver, and per-source delay/filter selection
   by azimuth/elevation. The current panning model is a stopgap.
2. **A real output backend.** shadPS4 uses OpenAL; SDL3 audio is the
   other obvious choice. The backend must open the device at 48 kHz
   stereo, submit buffers with low latency, and handle underruns
   gracefully.
3. **The audio syscall/library surface.** Games call libSceAudioOut /
   libSceAudio3d (and friends) through the NID system. Each of those
   functions needs an HLE implementation that feeds the mixer. The
   function signatures and buffer formats are a research task.
4. **3D audio objects.** Tempest renders hundreds of sources; the
   mixer must scale to that (per-source gain/pan/filter, voice
   stealing when the count exceeds the budget).
5. **Microphone / voice chat** (DualSense mic) — a separate input path,
   not started.

## Testing

- Unit tests cover mixing, WAV output and the spatializer's basic
  geometry (right/left/ahead, distance attenuation).
- Listening tests need a real backend; until then, `write_wav()` output
  is the verification path.
