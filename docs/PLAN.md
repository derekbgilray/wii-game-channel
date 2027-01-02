# Plan: original Wii game, installed as a channel

**Goal:** a game you wrote, with its own icon on the Wii Menu.
**Assumption:** this is an original homebrew game, not a repackaged commercial one.
**Status:** runs on a real Wii from the Homebrew Channel. Reading the saved Miis,
pointing, tilting and the controller test are confirmed there. Not tried yet:
MotionPlus, the Balance Board, and anything to do with the webcam or microphone.

## Main decision: build the game first, the WAD last

A WAD is only the installer. Everything that makes the game good happens in a
`.dol` program launched from the Homebrew Channel, where a bug means a reboot.
A bad WAD can stop the Wii Menu from loading, so it gets built once, at the end.

| | Forwarder WAD (recommended) | Full game inside the WAD |
|---|---|---|
| What is installed | A tiny launcher | The whole game |
| Game lives on | SD card | Wii internal memory |
| Updating the game | Copy one file | Rebuild and reinstall the WAD |
| Risky installs | Once | Every release |
| Works without the SD card | No | Yes |

Start with the forwarder. Revisit a full WAD only if running without the SD
card matters, and only when the game has stopped changing.

## Tools

| Job | Tool |
|---|---|
| Compiler and Wii library | devkitPPC + libogc (the `wii-dev` package group) |
| 2D graphics | GRRLIB, added in milestone 2 |
| Fast test | Dolphin on the PC |
| Real test | Homebrew Channel, by SD card or `make run` over Wi-Fi |
| Channel packaging | CustomizeMii (Windows) |
| Automatic builds | GitHub Actions, already configured |

Language is C. It matches the official examples, so there is more to copy from.

## Milestones

Each one ends with something you can check on the TV.

1. **Boots.** A dot follows the Wii Remote by pointing or tilting, HOME exits.
   *Done when:* it runs in Dolphin and on the Wii, and exits cleanly.
   *Added:* a Mii picker. The dot takes a saved Mii's name and favorite color.
   *Done when:* the real Wii lists its own Miis, and the chosen one shows in the game.
   *Added:* a controller test, to learn what works before choosing the mechanic.
   *Done when:* every controller we own has been tried on each page. Done, apart
   from MotionPlus and the Balance Board, which we do not have to hand.
2. **Draws.** Add GRRLIB, a sprite, and a steady 60 fps loop.
   *Done when:* a sprite follows the pointer smoothly on the real Wii.
3. **Plays.** One mechanic, one level, win and lose, restart.
   *Done when:* someone else can play it without instructions.
4. **Feels finished.** Title screen, sound, music, saving to SD.
   *Done when:* the save survives a power cycle, and a missing SD card
   shows a message instead of crashing.
5. **Becomes a channel.** Forwarder WAD with custom icon, banner and sound.
   *Done when:* the safety gate below is passed and the channel launches the game.

Keep game rules (movement, collision, scoring) in files that do not include
Wii headers. They can then be tested on a PC.

## Mii characters

Draw our own Mii-like characters instead of colored dots. Each Mii's record, in the
file we already read, also holds its height, build, skin tone, hair, eyes, eyebrows,
nose, mouth, glasses and facial hair, as numbered choices with sizes and positions.

- All art is original, so characters resemble the Miis without matching them exactly.
  No Nintendo face art or files.
- Still read-only, and no Mii data in the repo. Tests use made-up Miis.

Built in `source/mii.c` and `source/character.c`, with 14 hair styles standing in for
the console's 72, and similar groups for the other features. Positions in the file were
checked against the published rkg-utils package (facts only, its code is GPL).

*Still to do:* compare them with the real Miis on the Wii, and tune the skin tones,
hair styles, positions and eyebrow angles. Eye angles are read but not drawn yet.

## Webcam idea

Big movements only: jump, duck and side to side, for one or two people. Compare each
picture to an empty background and follow each person's outline in their own half.

The camera is a Ubisoft/Hercules WC04, which was sold for the Wii game Your Shape.

1. On the controller test's USB page, see that the Wii lists it, then press 1 to read
   how it sends video. *Ready to try when the camera arrives.*
2. Get a picture from it. This is the hard part: it needs our own driver.
3. Detect the movements. *Written in `source/body.c`, but only tested on made-up
   pictures, so expect to tune it with real ones.*

Stop after step 1 or 2 if it fails. The remote's infrared camera is the fallback.

## Microphone idea

Use a standard USB microphone for loudness, claps, blowing and humming. The Logitech
one sold with Rock Band and Guitar Hero (046D:0A03) is the best bet. Wii Speak is ruled
out: it needs firmware from Nintendo's games. Understanding words is not a goal.

The driver (`source/mic_wii.c`) and the listening code (`source/sound.c`) are written.
The listening is tested with made-up sounds only, and the driver has never run.

*Still to do:* try a real microphone, and tune the settings at the top of `sound.c`.
Check that sound from the TV does not set it off. Players should not need one.

## Milestone 5 safety gate

Do not install the WAD until every box is checked.

- [ ] Priiloader is installed and its menu opens (hold RESET while powering on)
- [x] A NAND backup from this Wii exists
- [ ] That backup is also copied to the PC
- [ ] BootMii status is known: boot2 or IOS only
- [ ] Title ID is type `00010001` with a 4-character code that matches nothing
      already installed and no known game. Never use `00000001` (system titles)
- [ ] WAD contains only this channel: no IOS, no System Menu
- [ ] Banner and icon use original art and kept the base template's layout
- [ ] WAD installs in Dolphin, and both the banner and the launch work there
- [ ] The uninstall steps are written down before installing

Dolphin passing is necessary, not sufficient. It can accept things a real Wii
rejects, which is why the backup and Priiloader come first.

## Open questions

1. What is the game? This sets the scope of milestones 2 and 3.
2. Which controls: pointer, tilt, or buttons only?
3. Is BootMii installed as boot2, or only as IOS?
4. What should the channel be called, and what 4-character ID?

## References

- devkitPro setup: https://devkitpro.org/wiki/Getting_Started
- Official examples: https://github.com/devkitPro/wii-examples
- GRRLIB: https://github.com/GRRLIB/GRRLIB
- CustomizeMii: https://www.wiibrew.org/wiki/CustomizeMii
- Brick types and prevention: https://wii.hacks.guide/bricks
- NAND backup: https://wii.hacks.guide/nand-backup
- Title IDs: https://wiibrew.org/wiki/Title_ID
