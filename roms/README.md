# Pasta de ROMs (Nintendo NES & Super Nintendo SNES)

Organize seus jogos nesta pasta nas duas categorias suportadas pelo Celo Arcade:

```text
roms/
├── Nintendo (NES)/          # Arquivos .nes
└── Super Nintendo (SNES)/   # Arquivos .sfc e .smc
```

## Como adicionar jogos no Celo Arcade

1. **Pelo PC (1 clique para importar toda a pasta `roms/`)**:
   - Abra o Celo Arcade no navegador (`http://192.168.1.200/` ou `http://celoarcade.local/`).
   - Entre em **JOGOS** e clique em **`+ IMPORTAR PASTA roms/`** (ou **`+ ADICIONAR ROM`** / arraste os arquivos na tela).
   - Os jogos são separados automaticamente nas categorias **Nintendo (NES)** e **Super Nintendo (SNES)**.

2. **Pelo Celular (ideal para Smart TV)**:
   - Em **JOGOS**, clique em **`QR ENVIAR PELO CELULAR`** (abre `/rom` no celular).
   - Escolha o arquivo `.nes`, `.sfc` ou `.smc` no celular — ele é enviado via Wi-Fi pelo ESP32-C3 direto para a TV.

> **Nota sobre GitHub:** o `.gitignore` ignora automaticamente arquivos `*.nes`, `*.sfc`, `*.smc` e `*.zip` em qualquer subpasta de `roms/` para evitar o envio de ROMs comerciais com copyright.
