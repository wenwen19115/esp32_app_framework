# Metalio Claw4 — board-specific BreezyBox patches

**Do not modify** `../../src/components/breezybox/`. All board changes belong in
this example under `components/breezybox/`.

## Override mechanism

`CMakeLists.txt`:

```cmake
set(EXTRA_COMPONENT_DIRS
    "components/breezybox"   # <-- first: wins over src/
    "../../src/components/breezy_term"
    "components"
)
```

## Patched files (example only)

| Path | Changes |
|------|---------|
| `components/breezybox/cmd/eget.c` | Gitee API + `browser_download_url`; retry/resume; skip 302 HTML body; ELF verify |
| `components/breezybox/cmd/wifi.c` | `CONFIG_ESP_WIFI_REMOTE_LIBRARY_HOSTED`: STA_START wait, event order, reconnect grace |

## Diff vs upstream

```bash
cd breezybox
git diff src/components/breezybox/cmd/eget.c examples/p4-metalio-claw-4/components/breezybox/cmd/eget.c
git diff src/components/breezybox/cmd/wifi.c examples/p4-metalio-claw-4/components/breezybox/cmd/wifi.c
```

Upstream `src/components/breezybox/cmd/{eget,wifi}.c` must stay at stock GitHub/generic WiFi behavior.
