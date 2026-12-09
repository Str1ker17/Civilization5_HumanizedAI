# Frame capture of the DX11 game (2026-12-09)

Goal: get the real draw calls, shaders, constant buffers and textures of one game frame, to port them to the puzzle page.

## Setup
- Slot p99 (game-shot.sh slot): game dir `~/snap/steam/common/civ5-par/p99/game`, prefix next to it.
- `make-proton-wow64.sh`: hardlinked copy of Proton 11.0 without the 32-bit wine loader, so the 32-bit game runs in new WoW64 (64-bit unix side). Copies the launchers into `~/snap/steam/common/civ5-rd`.
- `launch.sh`: WoW64 Proton copy, `CivilizationV_DX11.exe`.
- `launch-old.sh`: normal Proton, `CivilizationV_DX11.exe`.
- `launch-rdwin.sh`: normal Proton, Windows RenderDoc `x86/renderdoccmd.exe capture` starts the game.
- `rd-shot.sh` / `ap-shot.sh`: like `look/game-shot.sh` but DX11 at max settings, the copied autoplay (`autoplay-rd.sh`, `autoplay-ap.sh`) uses the launchers above. `xkey.py` presses a key on the Xvfb display through XTEST.

## Findings
- In new WoW64 the DX11 exe crashes in its own memory pool: the pool sits at 0xFE000000 and the range check base+size overflows. `patch-pool.py` fixes the check in a copy of the exe (9 bytes at 0x45dc3f).
- Xvfb reports 0 Hz and DXVK divides by it: start Xvfb with `-extension RANDR`.
- RenderDoc Vulkan layer in new WoW64: winevulkan cannot map device memory through the layer (`VK_ERROR_OUT_OF_HOST_MEMORY`), the game crashes in the menu.
- Windows RenderDoc (D3D11 hooks) over DXVK: deadlock at the loading screen.
- apitrace win32 wrappers (dxgitrace.dll, dxgi.dll, d3d11.dll in the game dir) over DXVK: crash inside DXVK d3d11.
- With `PROTON_USE_WINED3D=1` the DX11 exe reaches the main menu; Proton then forces builtin d3d11/dxgi, so the apitrace wrappers need `WINEDLLOVERRIDES=d3d11,dxgi=n,b`.
