# BreezyBox demo for Metalio Claw4

BreezyBox shell on the **Metalio Claw4** hardware (ESP32-P4 + ESP32-C5), ported from
[MetalioClaw4](https://github.com/CloudZao/MetalioClaw4) board config.

## What is included (MVP)

- **720×720 NV3051F** MIPI-DSI display (pins from `metalio-claw-4/config.h`)
- **Backlight** on GPIO 52 (PWM)
- **ESP-Hosted SDIO** to **ESP32-C5** with Metalio custom Slot 1 pin map
- BreezyBox shell on LCD + USB-Serial-JTAG
- `netup` command to start C5 WiFi (`wifi` / `httpd` / `eget` after that)

## Not included yet

Bluetooth keyboard, GT911 touch, 4G (NT26), audio, camera, IO expander, SD card, etc.

## Build

Requires ESP-IDF **5.5.2+** with the ESP32-P4 toolchain. C5 coprocessor firmware must
already be flashed on the device (same as MetalioClaw4 main firmware).

WiFi stack components (`esp_hosted`, `esp_wifi_remote`, …) are vendored under
`components/` (copied from MetalioClaw4) so the example builds without the
Espressif component registry.

### Local BreezyBox overrides (do not patch `src/`)

This example ships a **full copy** of breezybox under `components/breezybox/`.
`CMakeLists.txt` lists that path **before** `../../src/components/`, so IDF uses
the example copy only — **do not modify** `src/components/breezybox/`.

| File | Why patched (example-only) |
|------|----------------------------|
| `components/breezybox/cmd/eget.c` | Gitee releases (not GitHub), download retry, Gitee 302/HTML fix, ELF magic verify |
| `components/breezybox/cmd/wifi.c` | ESP-Hosted C5: wait for `WIFI_EVENT_STA_START`, safer reconnect, idempotent netif init |

Compare vs upstream:

```bash
git diff src/components/breezybox/cmd/eget.c examples/p4-metalio-claw-4/components/breezybox/cmd/eget.c
git diff src/components/breezybox/cmd/wifi.c examples/p4-metalio-claw-4/components/breezybox/cmd/wifi.c
```

```bash
cd examples/p4-metalio-claw-4
export IDF_COMPONENT_MANAGER=0   # use local components/ only
idf.py set-target esp32p4
idf.py build
idf.py -p <PORT> flash monitor
```

On Windows PowerShell:

```powershell
$env:IDF_COMPONENT_MANAGER = "0"
idf.py set-target esp32p4

# First build or if netup shows SPI pin 12: regenerate sdkconfig from defaults
Remove-Item sdkconfig -ErrorAction SilentlyContinue
idf.py reconfigure

idf.py build
idf.py -p COMx flash monitor
```

If `netup` logs `Resetting slave on SPI bus with pin 12`, the old **SPI/H2**
sdkconfig is still in use — delete `sdkconfig` and run `idf.py reconfigure` as above.
Correct Metalio wiring uses **SDIO** `CLK=51 CMD=50 D0=49 D1=34 D2=31 D3=53 RST=54`.

If flash fails with `bootloader requires chip revision [v3.1 - v3.99] (this chip is v1.0)`,
delete `sdkconfig`, run `idf.py set-target esp32p4` again (loads `CONFIG_ESP32P4_SELECTS_REV_LESS_V3` from defaults), then rebuild.

On boot you should see a blue splash, then the BreezyBox welcome message.
Try `colortest` on the LCD. Use USB monitor for input until keyboard support is added.

## WiFi (C5)

```
> netup
> wifi scan
> wifi connect <ssid> [password]
> wifi status
> eget wenwen19115/elf_app
> vi
> wget https://example.com/
```

`eget` downloads `*.rv32.elf` from the **latest Gitee Release** into `/root/bin/`
(strips the `.rv32.elf` suffix, e.g. `vi.rv32.elf` → `/root/bin/vi`).

### Publish ELF apps on Gitee

1. Build BreezyBox-compatible ELF (name must end with `.rv32.elf` on ESP32-P4).
2. Open your Gitee repo → **发行版** → **创建发行版**.
3. Set tag (e.g. `1.0.0`), upload assets: `vi.rv32.elf`, `wget.rv32.elf`, …
4. On device: `eget <owner>/<repo>` (example: `eget wenwen19115/elf_app`).

Release API used by firmware:

`https://gitee.com/api/v5/repos/wenwen19115/elf_app/releases/latest`

`netup` waits for the SDIO link to the C5 and initializes the network stack.
Do not skip it before the first `wifi` or `eget` command.

## ELF apps (`eget` / `vi` / `wget` / `termbench`)

Downloaded `*.rv32.elf` files are loaded by **elf_loader** at runtime. The firmware
must export every symbol the app references (see `components/elf_loader/src/esp_all_symbol.c`).

After changing exports or adding new host APIs, rebuild. Optionally regenerate the full
table from the firmware ELF (same flow as `examples/p4-tanmatsu` Readme).

**Usage tips:**

- `wget` needs a URL: `wget https://example.com/file.txt`
- `termbench` runs a display benchmark (may take several seconds)
- `vi` is interactive — type on the **USB serial monitor** (no on-board keyboard in this MVP)
- If a command returns instantly with no output, reflash after enabling
  `CONFIG_ELF_LOADER_CUSTOMER_SYMBOLS` and watch for `ELF relocate failed` in the log

## Pin reference

| Function | GPIO |
|----------|------|
| LCD reset | 3 |
| Backlight | 52 |
| SDIO CMD | 50 |
| SDIO CLK | 51 |
| SDIO D0 | 49 |
| SDIO D1 | 34 |
| SDIO D2 | 31 |
| SDIO D3 | 53 |
| C5 reset | 54 |

## License

MIT — see repository LICENSE.
