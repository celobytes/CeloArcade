# Celo Arcade — Console Retrô NES & Super Nintendo no ESP32-C3 SuperMini

Transforme um único **ESP32-C3 SuperMini** (sem fios, sem solda e sem componentes extras) em um **console retrô 100% offline** para **Nintendo (NES)** e **Super Nintendo (SNES)** acessível pelo navegador da Smart TV ou PC — totalmente navegável por **celular** ou **controle Xbox / PlayStation / USB**, até na tela de Wi-Fi!

<p align="center">
  <img src="docs/tela-inicial.png" alt="Tela Inicial do Celo Arcade" width="760">
</p>

---

## Recursos

- **Emulação NES + SNES 100% offline no ESP32-C3**:
  - **Nintendo (NES)** via *JSNES* (~22 KB gzip)
  - **Super Nintendo (SNES)** via *snes9x2005* em JS puro (~204 KB gzip)
  - **Proporção original 4:3 garantida**: os jogos nunca ficam esticados em TVs/monitores 16:9.
- **100% navegável por controle** (virtual no celular ou Xbox/PS/Switch/USB):
  - Tela inicial, categorias de jogos, exclusão de jogos, saída do jogo (`START + SELECT`) e até a **configuração de Wi-Fi com teclado virtual na tela**.
- **Biblioteca por categorias + Gráfico de Armazenamento**:
  - Organizada automaticamente em **`Nintendo (NES)`** e **`Super Nintendo (SNES)`** (espelhando a pasta `roms/`).
  - Barra visual de armazenamento (limite seguro de **4 MB**) mostrando espaço usado por console e estimativa de quantos jogos ainda cabem, com opção de **deletar jogos** (`X`) para liberar espaço.
- **Envio fácil de ROMs pelo Celular ou PC**:
  - **Smart TV / Celular**: QR Code dedicado (`/rom`) abre a tela de envio de arquivos `.nes`, `.sfc` e `.smc` no celular e transmite via Wi-Fi pelo ESP32-C3 direto para a TV.
  - **PC**: botão **`+ IMPORTAR PASTA roms/`** (importa toda a pasta em 1 clique), **`+ ADICIONAR ROM`** ou arrastar e soltar.
- **Zero bibliotecas externas** e **OTA sem fio** (`ArduinoOTA` + `/api/ota`).

<p align="center">
  <img src="docs/menu-jogos.png" alt="Biblioteca de Jogos NES e SNES em Grade de Cartuchos" width="760">
</p>

---

## Controles (Celular, Xbox / PlayStation / USB e Teclado)

<p align="center">
  <img src="docs/controle-celular.png" alt="Controle Mobile em Modo SNES" width="640">
</p>

### 1. Celular (`/controle` ou `/rom`)
- O **1º celular** assume o **Jogador 1** (azul) e o **2º celular** assume o **Jogador 2** (rosa).
- Alterna automaticamente entre **Modo NES** e **Modo SNES** (`X`, `Y`, `A`, `B`, `L`, `R`, `START`, `SELECT`).
- Botão **`+ ROM`** no topo para enviar jogos a qualquer momento.

### 2. Controles Xbox / PlayStation / 8BitDo / USB (PC ou Smart TV)
- Pareie até **2 controles** no PC ou na Smart TV — detecção automática via *Gamepad API* (funciona misturado com celular!).
- **Navegação nos menus e Wi-Fi**: `▲▼◀▶` mover na grade 2D, `L`/`R` trocar categoria (`Todos` / `NES` / `SNES`), `A` confirmar / jogar, `Y` adicionar jogo, `X` deletar jogo, `B` voltar.
- **Sair do jogo para o menu**: segure **`START + SELECT`** por ~1 segundo (ou `Esc` no teclado).

### 3. Teclado do PC
| Ação | Jogador 1 (NES / SNES) | Jogador 2 (NES / SNES) |
| :--- | :--- | :--- |
| **Direcional** | Setas (`↑` `↓` `←` `→`) | `I` `J` `K` `L` |
| **A / B** | `X` (A) / `Z` (B) | `U` (A) / `H` (B) |
| **X / Y (SNES)** | `S` (X) / `A` (Y) | `O` (X) / `N` (Y) |
| **L / R (SNES)** | `Q` (L) / `W` (R) | `P` (L) / `M` (R) |
| **Start / Select** | `Enter` / `Shift Dir.` | `B` / `V` |
| **Sair do Jogo** | `Esc` | — |

---

## Como Instalar (Arduino IDE)

1. Instale a **Arduino IDE** e adicione a URL da Espressif em **Arquivo → Preferências**:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
2. Em **Ferramentas → Placa → Gerenciador de Placas**, instale **esp32** (by Espressif Systems).
3. Abra [`CeloArcade.ino`](CeloArcade.ino) e configure em **Ferramentas**:
   - **Placa**: `ESP32C3 Dev Module`
   - **USB CDC On Boot**: `Enabled`
   - **Partition Scheme**: `Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)`
4. Clique em **Carregar (Upload)**.

---

## Primeiro Uso e Configuração de Wi-Fi

<p align="center">
  <img src="docs/config-wifi.png" alt="Tela de Configuração de Wi-Fi" width="420">
</p>

1. Ligue o ESP32-C3 SuperMini na energia e conecte na rede Wi-Fi **`CELOARCADE`** (sem senha).
2. Abra `http://192.168.4.1` no navegador.
3. Escolha sua rede Wi-Fi 2.4 GHz (pode digitar a senha usando o **teclado virtual pelo controle**!) ou clique em **PULAR → JOGOS** para jogar em modo AP direto.
4. **Reset de Wi-Fi**: segure o botão **`BOOT`** (`GPIO 9`) na placa por **3 segundos** até o LED piscar rápido.

---

## Estrutura do Projeto

```text
CeloArcade/
├── CeloArcade.ino       # Firmware ESP32-C3 (Wi-Fi, HTTP, WebSocket, Relay ROM, mDNS, OTA)
├── web_assets.h         # Interface web + emuladores NES e SNES comprimidos em GZip (~255 KB)
├── build_assets.ps1     # Script PowerShell para regerar web_assets.h
├── roms/                # Pasta local para organizar suas ROMs (ignorada no Git)
│   ├── Nintendo (NES)/
│   ├── Super Nintendo (SNES)/
│   └── README.md
├── web/
│   ├── tv.html          # Tela principal + Biblioteca NES/SNES (4:3) + Gráfico + Gamepad API
│   ├── pad.html         # Controle virtual mobile (NES/SNES) + Tela de envio /rom
│   ├── wifi.html        # Configuração de Wi-Fi com navegação por controle e teclado virtual
│   ├── nes.min.js       # Emulador NES (JSNES)
│   └── snes.min.js      # Emulador SNES (snes9x2005 JS)
├── docs/                # Imagens do README
├── .gitignore
└── LICENSE
```

---

## Créditos e Licença

- Emulador NES: [bfirsh/jsnes](https://github.com/bfirsh/jsnes) (MIT).
- Emulador SNES: [lrusso/SuperNintendo](https://github.com/lrusso/SuperNintendo) / `snes9x2005`.
- Distribuído sob a licença **MIT**. Veja [LICENSE](LICENSE).
