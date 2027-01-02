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

## Controls

Choose a Mii with Up, Down and A, or "No Mii" for a plain dot. You play as a cartoon
character drawn from that Mii's features, with its name and favorite color.

Point at the TV to move. A switches between pointing and tilting, B goes back
to the middle, - reopens the Mii list, HOME exits. If tilt moves the wrong way, flip
`TILT_RIGHT_SIGN` or `TILT_DOWN_SIGN` in `source/main.c`. Speed and smoothing are
at the top of `source/dot.c`.

### Controller test

Press 1 on the Mii list. - and + change page, HOME goes back. It shows whichever
remote is being pressed.

| Page | Shows |
|---|---|
| Wii Remote | buttons, motion, gestures, pointer, battery; B rumbles, 2 beeps |
| Plugged in | Nunchuk or Classic Controller, and the Balance Board |
| GameCube | buttons, sticks, triggers; B on it rumbles |
| Lights | the infrared points the remote's camera sees |
| MotionPlus | turning speed on all three axes, without a Nunchuk plugged in |
| Everyone | all connected controllers at once |
| USB | USB devices; press 1 to see how a webcam sends video |
| Sound | Loudness, claps, blowing and hummed notes from a USB microphone |

If a direction reads backwards, flip its sign in `to_vec` in `source/lab_wii.c`.
Gesture sensitivity is at the top of `source/motion.c`.

## Layout

    source/main.c    Wii setup, controls, main loop
    source/dot.c     dot movement and drawing, no Wii code
    source/mii.c     turns the Mii file into names and features, no Wii code
    source/mii_wii.c reads the Mii file from the console
    source/picker.c  the Mii list, no Wii code
    source/player.c  the player in the game, no Wii code
    source/character.c  draws a character from a Mii's features, no Wii code
    source/lab.c     controller test screens, no Wii code
    source/lab_wii.c reads the controllers for the test
    source/motion.c  gestures and turning speed, no Wii code
    source/sound.c   hears claps, blowing and notes, no Wii code
    source/usbmic.c  reads a microphone's description of itself, no Wii code
    source/mic_wii.c gets sound from a USB microphone
    source/usbcam.c  reads a webcam's description of itself, no Wii code
    source/body.c    finds jumps, ducks and side steps in pictures, no Wii code.
                     Not used by the game yet: it needs a webcam driver first
    source/text.c    pixel font, no Wii code
    tests/           PC tests, run with `make test`
    hbc/meta.xml     Homebrew Channel listing
    docs/PLAN.md     milestones, decisions, WAD safety gate

## Miis

The game only ever reads the console's Miis: names, colors and features. Characters are
our own drawings, not Nintendo's art, so they resemble the Miis without matching them.
It never changes them or copies them to the SD card, and `make test` fails if the
code gains a call that could write to the Wii's storage. Never commit Mii data; the
tests use made-up Miis. In Dolphin, the list shows the Miis in Dolphin's own storage.

If the list shows an error, the Miis could not be read. -102 means the Wii refused
access, -106 means there is no Mii file, and -1000 means the file looks damaged.

Never commit WADs, NAND dumps or console keys. `.gitignore` blocks the usual names.

## License

[MIT](LICENSE)
