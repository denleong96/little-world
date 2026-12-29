# Little World

M-VAVE FM-1 firmware for a two year old: every key wakes a friend. Private: it carries generated voice recordings.

- `world/` the app: `world.c` (motion, drawing), `sound.h`, `paint.h`, `clips.h` (made from `world/clips` by `tools/make_clips.py`)
- `recordings/` the ElevenLabs originals; `tools/cut_clips.py` cuts them
- Built on [fm1-base](https://github.com/charlesvestal/fm1-base) (MPL-2.0), at the commit in `FM1_BASE`
- Every push builds the firmware and puts the installer on the `installer` branch
