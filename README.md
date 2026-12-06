# DigiCat Room

A cozy interactive desktop cat simulator for ESP32 Cheap Yellow Display (CYD), based on [DigiCat by Aqua](https://github.com/aquascape123/digicat).

**Version 3.1.2 — development preview.** This version compiles for the default dual-USB CYD profile using Arduino CLI 1.6.0, Espressif ESP32 Arduino core 3.3.10, and LovyanGFX 1.3.1. Flashing and on-device animation have not been verified for 3.1.2. Earlier versions ran on the dual-USB CYD board.

## Features

- Single or dual cats, with 12 selectable coat styles and shared care statistics.
- 25 dual-cat scenes, including grooming, cuddling, kneading, play, naps and furniture interactions.
- Furniture, plants, aquarium, mini-games, mood bubbles and optional Christmas decorations.
- Compact status icons, fixed backlight mode and an optional idle viewing mode.
- Offline play and flash persistence; optional Wi-Fi time synchronization.

## Hardware and installation

The default target is the ESP32-2432S028 dual-USB CYD (USB-C + Micro USB, 240 × 320 resistive touchscreen). It uses the alternative ILI9341 initialization in LovyanGFX. Other board profiles are inherited from the upstream project and have not been retested with this version.

1. Install Arduino IDE 2.x and the ESP32 Arduino board package. The development device previously used ESP32 core 3.3.10-cn.
2. Install LovyanGFX via Library Manager.
3. Download or clone this repository. Open `DigiCat/DigiCat.ino` (a comment-only entry file; `setup()` and `loop()` live in `app.cpp`).
4. Select ESP32 Dev Module and the appropriate serial port. Check `DigiCat/config.h` for the board profile.
5. Compile and upload. Avoid full flash erase if you want to retain an existing pet save. Follow the touch calibration prompts if needed.

No precompiled firmware or web installer for this fork is provided yet. The upstream web installer installs upstream firmware, not DigiCat Room.

## Controls

- FEED, PLAY, SLEEP / WAKE: care for the cats.
- CATS: select one or two cats and their coats.
- Tap the title heart in dual-cat mode to preview scenes; AUTO returns to automatic playback.
- HOME: furniture, plants, aquarium, display and seasonal options.
- GAMES: mini-games.
- Furniture scenes require the relevant furniture to be purchased and visible in automatic mode; action previews can temporarily display it for free.

## Privacy and configuration

Wi-Fi is disabled by default. `DigiCat/room_clock.h` contains placeholder credentials only. Never commit your actual Wi-Fi password. No cloud AI API is required.

## 中文说明

这是基于原版 DigiCat 开发的桌面双猫养成项目，默认适配 2.8 寸双 USB 黄色 ESP32 开发板。支持单猫/双猫、12 种外观、25 种双猫情节、家具活动、圣诞装饰、小游戏、植物和鱼缸养成。详细操作及历史版本说明见 [使用说明](使用说明.txt)。

3.1.2 是开发预览版。默认双 USB 配置已通过 ESP32 工具链编译；此版本尚未刷入实机验证。

## License and credits

MIT License; see [LICENSE](LICENSE). Original DigiCat copyright (c) 2025 Aqua. DigiCat Room is an independently modified derivative, not an official upstream release. Thanks to Aqua, LovyanGFX, Espressif and the CYD community. Upstream documentation is retained in [Original README.md](Original%20README.md); its case and web-flasher links describe upstream resources and are not included here.
