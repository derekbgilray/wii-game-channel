# wii-game-channel

An original Wii homebrew game that will end up as a channel on the Wii Menu.
The name is a placeholder. Read [docs/PLAN.md](docs/PLAN.md) first.

## Build

Install [devkitPro](https://devkitpro.org/wiki/Getting_Started), then install the
Wii tools (use `pacman` instead of `dkp-pacman` on Windows):

    dkp-pacman -S wii-dev

Then, from this folder:

    make        # builds wii-game-channel.dol
    make dist   # stages dist/apps/ for the SD card

No local compiler? Push to GitHub and download `sd-card` from the Actions run.

## Run

- **Dolphin:** open `wii-game-channel.dol`.
- **Wii, SD card:** copy `dist/apps` to the card's root, then open the Homebrew Channel.
- **Wii, Wi-Fi:** set `WIILOAD=tcp:<wii-ip>`, open the Homebrew Channel, run `make run`.

## Layout

    source/main.c    the program (milestone 1: boot, input, exit)
    hbc/meta.xml     Homebrew Channel listing
    docs/PLAN.md     milestones, decisions, WAD safety gate

Never commit WADs, NAND dumps or console keys. `.gitignore` blocks the usual names.
