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

## What works: apitrace over wined3d
- `ap-shot.sh SAVE X,Y OUT.png`: copies the apitrace win32 wrappers (dxgitrace.dll, dxgi.dll, d3d11.dll) into the slot game dir, runs the game with `PROTON_USE_WINED3D=1 WINEDLLOVERRIDES=d3d11,dxgi=n,b` and `TRACE_FILE`, loads the save, removes the wrappers at the end. The trace grows about 100 MB a minute in the menu (snappy).
- wined3d gives the game feature level 11 (ps_5_0, hull and domain shaders present). The game records its frames on deferred contexts (FinishCommandList, ExecuteCommandList).
- `apiframe.py TRACE OUTDIR`: reads `apitrace dump` of the Linux build, follows the state of every context and command list, takes the last presented frame with draws and writes `frame.txt` (one line per draw: shaders as offsets of their DXBC in CivilizationV_DX11.exe, render target, constant buffer writes), `frame.json`, `cb/<call>.txt` (constant buffers as float4 rows) and the blobs. `TEX=1` also writes the bound 2D textures as PNG (BC1-3, RGBA8, R8) into `tex/`, with the view format (UNORM or UNORM_SRGB) in `frame.txt`.
- Textures drawn by the game itself (render targets) have no data in the trace; `d3dretrace.exe` from the same win32 build can replay it under wine (`-D CALL` state dump, `-S` snapshots).
