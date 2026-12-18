# libshake

Camera shake para sa NBA 2K20 (Android): free throw, dunk, at mas malakas sa clutch (huling 2 minuto ng quarter).

## Build
Mag-push sa `main`. Gagawa ang GitHub Actions ng `libshake.so`. I-download sa **Actions → run → Artifacts**.

## Gamit
1. Ilagay ang `libshake.so` sa `lib/arm64-v8a/` ng APK.
2. Dapat naka-link ang game lib (`libnba2k20_clean_opt.so`) sa `libshake.so`.
3. Pang-on/off: `Android/data/<package>/files/shake.cfg` (`1` = on, `0` = off).

## I-tune
Sa taas ng `libshake.c`: `SHAKE_POWER`, `DUNK_POWER`, `CLUTCH_MULT`, `CLUTCH_SECS`.
