# Celo Arcade — Offline NES & SNES Retro Mini Console on ESP32 (4MB+)

Turn any **ESP32 board with 4MB+ Flash** (**ESP32-C3 SuperMini**, **ESP32-S3 SuperMini / Zero**, **ESP32-S2 Mini**, **ESP32-C6 SuperMini**, or **Classic ESP32 DevKit / D1 Mini**) — with zero wires, no soldering, and no external components — into a **100% offline retro game console** for **Nintendo (NES)** and **Super Nintendo (SNES)**. Open it in any Smart TV or PC browser and play using **smartphones as wireless controllers** or **Xbox / PlayStation / USB gamepads**, with built-in **English & Portuguese (`EN` / `PT`)** language switching and full gamepad navigation across every screen!

<p align="center">
  <img src="docs/tela-inicial.png" alt="Celo Arcade Home Screen" width="760">
</p>

> [!IMPORTANT]
> **NO GAMES / ROMS ARE INCLUDED IN THIS REPOSITORY OR FIRMWARE.**
> For copyright reasons, Celo Arcade ships empty. You must provide **your own legally obtained ROM files** and place them in the `roms/` folder (or upload them from your PC or smartphone).

---

## Supported Nintendo Consoles

Celo Arcade runs both emulators **100% offline directly from the ESP32-C3 Flash** (no internet required) and renders games in their **original 4:3 aspect ratio** (never stretched on 16:9 TVs):

| Console | Supported Formats | Local Folder (`roms/`) | Emulator Core |
| :--- | :--- | :--- | :--- |
| **Nintendo Entertainment System (NES)** | `.nes` | `roms/Nintendo (NES)/` | *JSNES* (~22 KB gzip) |
| **Super Nintendo (SNES)** | `.sfc`, `.smc` | `roms/Super Nintendo (SNES)/` | *Snes9x 2005 JS* (~204 KB gzip) |

---

## Game Library & 4 MB Storage Meter

<p align="center">
  <img src="docs/menu-jogos.png" alt="Celo Arcade Cartridge Grid & 4 MB Storage Bar" width="760">
</p>

- **Console-style 2D Cartridge Grid**: games are automatically sorted into **`NES`** and **`SNES`** categories, with clean titles (filename tags like `(USA)`, `[!]`, `(Rev 1)` are automatically stripped).
- **Safe 4.00 MB Storage Limit**: a visual storage bar in the header shows used space per console and estimates how many more NES/SNES games fit.
- **Delete Games Anytime**: press **`X`** on the controller (or click **DELETAR**) to remove any game and free up space for new ones.

---

## How to Add Your Own Games (ROMs)

<p align="center">
  <img src="docs/add-game-modal.png" alt="Add Game Modal with Phone QR Code and PC Import" width="760">
</p>

First, place your own `.nes`, `.sfc`, or `.smc` files inside the corresponding subfolder in `roms/`:

```text
roms/
├── Nintendo (NES)/          # Put your .nes files here
└── Super Nintendo (SNES)/   # Put your .sfc / .smc files here
```

Then choose **any of the 3 ways** to load games into Celo Arcade:

### 1. Send from Smartphone via QR Code *(Best for Smart TVs)*
1. Open **JOGOS** on your TV and press **`Y`** (or click **`+ ADICIONAR`**).
2. Scan the **`/rom`** QR Code on the left side of the modal with your phone.
3. Tap **Escolher Jogo do Celular** and select a `.nes`, `.sfc`, or `.smc` file.
4. Your phone streams the ROM over Wi-Fi through the ESP32-C3 straight to the TV, saves it to the library, and launches the game automatically!
*(You can also tap **`+ ROM`** anytime from the top bar of the phone controller.)*

### 2. Import the Entire `roms/` Folder in 1 Click *(Best for PC)*
1. Open **JOGOS** → **`+ ADICIONAR`** → **`IMPORTAR PASTA roms/ (PC)`**.
2. Select your local `roms/` folder — Celo Arcade automatically imports and categorizes all `.nes` and `.sfc`/`.smc` files.

### 3. Pick Individual Files or Drag & Drop *(PC)*
- Click **`ESCOLHER ARQUIVO (PC)`**, or simply **drag and drop** `.nes` / `.sfc` / `.smc` files anywhere onto the browser window.

---

## Controllers (Smartphone, Xbox / PlayStation / USB & Keyboard)

Every single screen in Celo Arcade — Home, Games Grid, Add Game, Delete Confirmation, In-Game, and Wi-Fi Setup — is **100% controllable with a gamepad**.

<p align="center">
  <img src="docs/controle-celular.png" alt="Mobile Virtual Controller in SNES Mode" width="640">
</p>

### 1. Smartphone Virtual Controller (`/controle` or `/c`)
- Scan the **Conectar Controle** QR Code from the Home screen.
- **1st phone** automatically becomes **Player 1** (blue); **2nd phone** becomes **Player 2** (pink).
- Automatically switches layout between **NES** (2 buttons) and **SNES** (`X`, `Y`, `A`, `B`, `L`, `R`, `START`, `SELECT`).
- Top bar shortcuts:
  - **`INÍCIO`** (red button): closes the current game immediately and returns to the Home screen.
  - **`+ ROM`**: send a new game from your phone to the TV.
  - **`LADO`** (left-handed swap), **`VIBRA`** (haptic feedback), and **`TELA CHEIA`** (fullscreen).

### 2. Physical Gamepads — Xbox / PlayStation / Switch Pro / 8BitDo / USB
- Pair up to **2 Bluetooth or USB controllers** directly to your **PC or Smart TV** (uses the browser's native *Gamepad API* — zero extra load on the ESP32-C3, and you can even mix P1 Xbox + P2 Phone!).
- **UI Navigation**:
  - `D-Pad / Left Stick`: move through menus & 2D cartridge grid
  - `L` / `R` (`LB` / `RB`): switch category (`ALL` / `NES` / `SNES`)
  - `A`: confirm / launch game / open virtual keyboard
  - `Y`: open **Add Game** modal
  - `X`: delete selected game
  - `B`: go back
  - **Exit running game**: hold **`START + SELECT`** for ~1 second (or tap **`INÍCIO`** on the phone controller).

### 3. PC Keyboard Controls
| Action | Player 1 (NES / SNES) | Player 2 (NES / SNES) |
| :--- | :--- | :--- |
| **D-Pad** | Arrow Keys (`↑` `↓` `←` `→`) | `I` `J` `K` `L` |
| **A / B** | `X` (A) / `Z` (B) | `U` (A) / `H` (B) |
| **X / Y (SNES)** | `S` (X) / `A` (Y) | `O` (X) / `N` (Y) |
| **L / R (SNES)** | `Q` (L) / `W` (R) | `P` (L) / `M` (R) |
| **Start / Select** | `Enter` / `Right Shift` | `B` / `V` |
| **Exit Game** | `Esc` | — |

---

## Supported ESP32 Boards (4MB+ Flash)

Celo Arcade automatically detects your ESP32 target at compile time and configures the onboard LED and `BOOT` reset button:

| Board / Family | Flash Required | Onboard LED | `BOOT` Reset Button | Arduino IDE Board |
| :--- | :---: | :---: | :---: | :--- |
| **ESP32-C3 SuperMini** *(tested)* | 4 MB+ | `GPIO 8` (active LOW) | `GPIO 9` | `ESP32C3 Dev Module` |
| **ESP32-S3 SuperMini / Zero** | 4 MB+ | `LED_BUILTIN` / `GPIO 48` | `GPIO 0` | `ESP32S3 Dev Module` |
| **ESP32-S2 Mini** | 4 MB+ | `GPIO 15` | `GPIO 0` | `ESP32S2 Dev Module` |
| **ESP32-C6 SuperMini** | 4 MB+ | `GPIO 15` | `GPIO 9` | `ESP32C6 Dev Module` |
| **Classic ESP32 (WROOM / D1 Mini)** | 4 MB+ | `GPIO 2` | `GPIO 0` | `ESP32 Dev Module` |

- **Cable**: 1x USB-C / Micro-USB data cable for flashing (afterwards any 5V USB charger or TV USB port works).
- **Language Switcher**: toggle **`LANGUAGE: ENGLISH` / `IDIOMA: PORTUGUES`** right on the Home screen (automatically syncs across TV, mobile controller, and Wi-Fi setup!).

---

## Installation (Arduino IDE)

1. Install **Arduino IDE** (2.x recommended).
2. In **File → Preferences**, add the Espressif board manager URL to *Additional Boards Manager URLs*:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. In **Tools → Board → Boards Manager**, install **esp32** (by Espressif Systems).
4. Clone or download this repository and open [`CeloArcade.ino`](CeloArcade.ino).
5. Set the following options under **Tools**:
   - **Board**: `ESP32C3 Dev Module` *(or `Nologo ESP32C3 Super Mini`)*
   - **USB CDC On Boot**: `Enabled` *(required for USB Serial Monitor logs)*
   - **Partition Scheme**: `Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)` *(required — firmware + NES & SNES cores use ~1.40 MB)*
   - **Port**: select your ESP32-C3 COM / `/dev/ttyACM*` port
6. Click **Upload**.

> **Zero external libraries** and **no SPIFFS/LittleFS upload required** — the entire web UI and both emulators are gzip-compressed inside `web_assets.h` (~257 KB total).

---

## First Boot & Wi-Fi Setup (With Gamepad Virtual Keyboard)

<p align="center">
  <img src="docs/config-wifi.png" alt="Wi-Fi Setup Screen" width="420">
</p>

1. Power on the ESP32-C3 SuperMini and connect your phone or PC to the **`CELOARCADE`** Wi-Fi network *(open, no password)*.
2. Open your browser and go to:
   ```
   http://192.168.4.1
   ```
3. Select your 2.4 GHz home Wi-Fi network, enter the password (works with mouse/touch or the built-in **gamepad virtual keyboard**), and set a fixed IP (e.g., `192.168.1.200`) — or click **PULAR → JOGOS** to play directly in AP mode without a router.
4. After reboot (~5 seconds), open `http://192.168.1.200/` or `http://celoarcade.local/` on your Smart TV or PC.
5. **Wi-Fi Reset**: hold the onboard **`BOOT`** button (`GPIO 9`) for **3 seconds** until the LED flashes rapidly.

---

## Project Structure

```text
CeloArcade/
├── CeloArcade.ino            # ESP32-C3 firmware (Wi-Fi, HTTP, WebSocket, ROM Relay, mDNS, OTA)
├── web_assets.h              # Gzip-compressed web UI + NES & SNES emulators (~257 KB)
├── build_assets.ps1          # PowerShell script to rebuild web_assets.h after editing web/
├── roms/                     # Local folder for your own ROMs (ROM files are gitignored)
│   ├── Nintendo (NES)/
│   ├── Super Nintendo (SNES)/
│   └── README.md
├── web/
│   ├── tv.html               # TV/PC UI + NES/SNES emulators (4:3) + 4 MB storage chart + Gamepad API
│   ├── pad.html              # Mobile virtual controller (NES/SNES) + /rom upload screen
│   ├── wifi.html             # Wi-Fi setup with full gamepad navigation & virtual keyboard
│   ├── nes.min.js            # NES emulator core (JSNES)
│   └── snes.min.js           # SNES emulator core (Snes9x 2005 JS)
├── docs/                     # Screenshots used in this README
├── .gitignore
└── LICENSE
```

---

## Wireless OTA Updates

Once connected to your network, you can update the firmware wirelessly:
- **Arduino IDE**: select the network port `celoarcade` under **Tools → Port**.
- **HTTP (`POST /api/ota`)**: upload the compiled `.bin` directly to `http://<CONSOLE_IP>/api/ota`.

> **Security note**: OTA and `/wifi` are unauthenticated for home convenience. Use Celo Arcade only on trusted local networks.

---

## Credits & License

- NES Emulator Core: [bfirsh/jsnes](https://github.com/bfirsh/jsnes) (MIT License)
- SNES Emulator Core: [lrusso/SuperNintendo](https://github.com/lrusso/SuperNintendo) / `snes9x2005`
- Licensed under the **MIT License** — see [LICENSE](LICENSE) for details.
