# ROMs Folder (Nintendo NES & Super Nintendo SNES)

> **No commercial games/ROMs are included in this repository.** Place your own legally obtained ROM files in the subfolders below:

```text
roms/
├── Nintendo (NES)/          # .nes files
└── Super Nintendo (SNES)/   # .sfc and .smc files
```

## How to Load Games into Celo Arcade

1. **From PC (1-click folder import)**:
   - Open Celo Arcade in your browser (`http://192.168.1.200/` or `http://celoarcade.local/`).
   - Go to **JOGOS** → **`+ ADICIONAR`** → **`IMPORTAR PASTA roms/ (PC)`** (or drag & drop files directly onto the window).
   - Games are automatically sorted into **NES** and **SNES** categories (up to the 4 MB storage limit).

2. **From Smartphone (ideal for Smart TVs)**:
   - Open **JOGOS** → **`+ ADICIONAR`** on your TV and scan the **`/rom`** QR Code with your phone.
   - Pick any `.nes`, `.sfc`, or `.smc` file on your phone — it streams over Wi-Fi through the ESP32-C3 straight to the TV!

*(All `*.nes`, `*.sfc`, `*.smc`, and `*.zip` files inside this folder are automatically ignored by `.gitignore`.)*
