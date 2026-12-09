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
- In new WoW64 the DX11 exe crashes in its own memory pool: the game reserves the pool with MEM_TOP_DOWN, Wine puts it right under 4 GB (Windows keeps the top 64 KB free), and the range checks base+size overflow to 0. `patch-pool.py` patches a copy of the exe: the check at 0x45dc3f, and at 0x466e4e it drops MEM_TOP_DOWN from the reservation so the pool goes low and the other checks (0x46732a, 0x46734b and more) stay correct.
- In normal Proton mode the 32-bit process also holds llvmpipe of wined3d; at max settings the save load runs out of address space (`GL_OUT_OF_MEMORY`, `LLVM ERROR: Unable to allocate section memory!`). New WoW64 (`launch.sh`) keeps the GL driver on the 64-bit side.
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

## Frame of mixed64 (DX11, max settings, trace run 3)
- 51 frames in the trace (llvmpipe is slow: the save load took 21 min). The last frame has 1584 draws, 87 shader pairs.
- Terrain at max settings is not `d4d7e8`/`d4e688`. That pair is one big mesh (303k indices) with white textures, normal maps and A8 masks: ice.
- Terrain tiles: `d9ee40` (base textures into three 512x512 float targets), `da5f30` (202 draws of decals, roads, cliffs), `d97b30`, `da3698`, `d9a018`; then `cf0180`/`cf04f0` encode the tiles to BC1 on the GPU (64x64 R32G32_UINT targets) for 256x256 tile textures.
- Terrain on screen: tessellated `d83490` + HS `da68f0` + DS `da7080` + PS `d93e58`, 15 patches. DS outputs: v2.xy tile UV, v2.zw cloud UV `(world.xy + cb1[9].zw) * cb1[9].xy` (about 1/512), v3 map UV for the overlay and fog-of-war maps, v4 world position, v5 screen NDC.
- PS `d93e58`: shadow `s = saturate(t3(shadowproj(v4))) * cb1[25].x`; colour `gamma(lin(t8) * t9(v5) + lin(t0))` (t0 tile, t8 second tile, t9 screen-space sun glint, lin = pow 2.2); `c = lerp(c, LUT3(t7, c), s)` (shadow colour key); overlay `c = c * (1 - t1.a) + t1.rgb`; fog of war `c = lerp(cloud t5, c, t4.x)`, `c = lerp(c, LUT3(t6, c), t4.x * (1 - t4.y))`; haze `f = (1 - min(1, exp((1 - exp(dz * k1)) * |d|^2 * k2 / dz))) * LUT(t2, u = v5.y * 0.5 + 0.5, v = cb2[1].w)`, `c = lerp(c, cb2[0], f)` with d = v4 - camera cb1[19].
- Values in this frame: haze colour cb2[0] = (0.5725, 0.7137, 0.9529), k1 = -0.05, k2 = -6.1266e-13, row cb2[1].w = 0.34269; camera cb1[19] = (-800, -736.7, 424.3); sun cb1[17] = (0.433, -0.25, 0.866). The haze table 0x1d1d6188 (128x8) is 0 below 62% of the screen height and rises to 0.76 at the top in rows 2-3.
- Texture views: units and ice read BC1/BC2 as UNORM_SRGB, trees (`d1a388`) read their BC2 atlas as UNORM, terrain base textures in the tile pass are BC3_UNORM.
