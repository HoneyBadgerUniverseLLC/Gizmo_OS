# N06 — sound and music

Inspect physical RIA audio pins, PWM/DMA resources and timing references.
Design bounded native audio ABI with capability query, volume, tone,
multi-voice PSG-style synthesis, envelopes, stop/mute and optional PCM
streaming. Keep audio disabled/silent at boot; avoid clipping, DC offset,
unbounded ISR work and conflict with bus, Wi-Fi, VGA or USB. Test frequency,
duration, mixing, saturation, sample bounds, stop on app exit and error
handling using host fixtures. Build simple tone demo, music player/tracker
and SDK library; use original/public-domain test music and licensed assets.
Verify actual audio only with owner-approved hardware checks.
