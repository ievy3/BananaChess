<p align="center"><strong>English</strong> · <a href="README.ko.md">한국어</a></p>

<p align="center"><img src="packaging/logo/logo.svg" width="160" alt="A chess knight with a banana for a mane"></p>

<h1 align="center">BananaChess</h1>

<p align="center">
  <a href="https://github.com/ievy3/BananaChess/releases/latest"><img src="https://img.shields.io/github/v/release/ievy3/BananaChess?label=release&amp;labelColor=14553f&amp;color=facc3c" alt="Latest release"></a>
  <a href="https://github.com/Bananalinux/BananaLinux"><img src="https://img.shields.io/badge/BananaOS-0.8.1-facc3c?labelColor=14553f" alt="Tested with BananaOS 0.8.1"></a>
  <a href="#tested-on"><img src="https://img.shields.io/badge/for-RG%20DS%20%C2%B7%20RG%20DS%20Plus-facc3c?labelColor=14553f" alt="For the RG DS and the RG DS Plus"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-facc3c?labelColor=14553f" alt="License: GPL 3.0 or later"></a>
</p>

<p align="center"><strong>Play and watch chess on your RG DS or RG DS Plus.</strong><br>An unofficial <a href="https://lichess.org">Lichess</a> app for BananaOS: the clocks and the moves on the top screen, the board under your finger on the bottom one.</p>

<p align="center"><a href="https://github.com/ievy3/BananaChess/releases/latest"><strong>Download</strong></a> · <a href="#install">Install</a> · <a href="#buttons">Buttons</a> · <a href="docs/build.md">Build (Korean)</a></p>

<p align="center">
  <a href="docs/img/game.png"><img src="docs/img/game.png" width="48%" alt="A game: the clocks and the moves on the top screen, the board on the bottom one"></a>
  <a href="docs/img/home.png"><img src="docs/img/home.png" width="48%" alt="The home page"></a>
</p>

<p align="center"><sub>A game (left) and the home page (right). The players and the game are made up.</sub></p>

<details><summary>Against the computer, and the light colors</summary>

<p align="center">
  <a href="docs/img/ai.png"><img src="docs/img/ai.png" width="48%" alt="Setting up a game against the computer"></a>
  <a href="docs/img/light.png"><img src="docs/img/light.png" width="48%" alt="The same game in light colors"></a>
</p>
</details>

## What it does

- **Quick games** against people on Lichess: 10+0, 10+5, 15+10 or 30+0, casual or rated.
- **Games against Lichess's computer**, levels 1 to 8, with or without a clock.
- **Two players on one handheld**, without a network or an account. The game is kept when you quit.
- **Lichess TV:** the top games being played right now. No account needed.
- **Move pieces your way:** tap, drag, or use the d-pad.
- **Sign in with your phone:** scan a QR code and allow the app on lichess.org. You never type your password on the handheld.
- **In 10 languages:** English, German, Spanish, Finnish, Italian, Brazilian Portuguese, Russian, Simplified and Traditional Chinese, and Korean. The app starts in the language the handheld is set to. Native speakers have not checked the translations.
- **Light and dark colors**, sounds, and updates from inside the app.

## Install

You need BananaOS, Wi-Fi for everything but the game for two, and about 40 MB free on the card. The same download is for both handhelds.

1. Download `BananaChess-<version>-aarch64.zip` from the [latest release](https://github.com/ievy3/BananaChess/releases/latest) and unzip it.
2. Copy `BananaChess.sh`, the `BananaChess` folder and the `media` folder into `roms/ports/` on the SD card: over Wi-Fi with BananaOS's file sharing (**Settings > Network**), or with a card reader. If there is a `media` folder already, keep it and only add `media/box/BananaChess.png` to its `box` folder.
3. Open **BananaChess** in the handheld's Ports list. If it isn't there, restart the handheld.

To remove it, delete what you copied, and `home/.config/bananachess` for the settings and the sign-in.

## Buttons

| Button | During a game |
|---|---|
| D-pad, A | Choose a piece and a square |
| B | Let go of the piece, or go back to the present move |
| L / R | Look back through the moves |
| X | Turn the board around |
| Y | Take back or offer a draw, when that's possible |
| Start | Menu |
| Select | Large clocks |
| F + Start | Quit the app |

Everything on the bottom screen works by touch too.

## Tested on

An **RG DS** with BananaOS 0.8.1: signing in, starting games against the computer and against people, watching TV, and moving pieces by touch. It has **not been tried on a real RG DS Plus yet**, only at its screen size on a PC. A whole online game played to its end on the handheld, long use, and closing the lid with real sleep are still to be checked too.

**Something doesn't work?** Please [open an issue](https://github.com/ievy3/BananaChess/issues) with your handheld and BananaOS version. `log.txt`, `launcher.txt` and `crash.log` from `home/.config/bananachess` on the card help. **Never share `account.conf`** from the same folder: it holds your sign-in.

## Good to know

- **The clock runs on** while the handheld sleeps or its lid is shut, as Lichess keeps it.
- **No bullet or blitz against people:** Lichess allows apps like this one only the slower games.
- **Your sign-in is stored unencrypted on the card.** Before giving the card to anyone, sign out in the app and delete the folder `home/.config/bananachess`. You can also end the app's access on lichess.org, under Preferences > Security.

## License and credits

BananaChess is made by [Noctil Patchworks (@ievy3)](https://github.com/ievy3) and is free software under the [GNU GPL](LICENSE) v3 or later. It comes without any warranty. The logo, the icons, the sounds and the Club, Simple and Banana pieces were made for it, by code.

| Part | By | For | License |
|---|---|---|---|
| [chess-library](https://github.com/Disservin/chess-library) | disservin | Rules of chess | MIT |
| [cburnett](https://en.wikipedia.org/wiki/User:Cburnett) | Colin M.L. Burnett | The Classic pieces | GPL 2.0 or later |
| [Twinana](https://github.com/ievy3/Twinana) | Noctil Patchworks | The shell, drawing, updates | GPL 3.0 or later |
| [Banana Air](https://github.com/ievy3/Banana-Air) | Noctil Patchworks | Sign-in page for the phone | MIT |
| [banana-os-app-dev-guide](https://github.com/tonywei92/banana-os-app-dev-guide) | tonywei92 | Buttons, touch, sleep | MIT |
| [QR Code generator](https://www.nayuki.io/page/qr-code-generator-library) | Project Nayuki | QR codes | MIT |
| [stb_image](https://github.com/nothings/stb) | Sean Barrett | Reading pictures | Public domain / MIT |
| [Noto Sans CJK](https://github.com/notofonts/noto-cjk) | Adobe, Google | Font | OFL 1.1 |
| [DejaVu Sans](https://dejavu-fonts.github.io) | DejaVu, Bitstream, Tavmjong Bah | Font | Bitstream Vera, Arev |

These parts keep their own licenses: [the list](packaging/licenses/THIRD-PARTY.txt).

Games and broadcasts come through the public API of [Lichess](https://lichess.org). BananaChess is not made by, or affiliated with, Lichess.
