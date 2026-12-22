# mkds-android: RG Rotate fork

A personal fork of `RonyxDumb/mkds-android` (native Android port of the mkds decompilation). Branch
**`rg-rotate`**: tuned for the **Anbernic RG Rotate** (720 × 720 square screen, built-in pad, T618, Android 12).

Read before working:
- `docs/rg-rotate/UI_REQUIREMENTS.md`: the requirements (R1–R17) and the status of each.
- `docs/rg-rotate/HANDOFF.md`: what this branch changed, how to build (Docker, `~/mods/build-env/`), a checklist
  for the first session on the device, remaining UI work, and the performance plan.
- `README.md`: upstream's own overview (features, building, the headless Linux test build).

Rules:
- Mark fork changes with an `RG Rotate fork` comment. Key them off the display shape (`Handheld.isSquare`), not
  the device model, so phones keep upstream's behaviour and upstream merges stay easy.
- No game content goes in the repo (no ROM, no extracted assets).
- Keep the two docs above current as items get verified on the device (change "verify" / "todo" to done, with
  what you found).
