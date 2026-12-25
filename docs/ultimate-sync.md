# Sims3-NX on the renut ultimate base

- **Base:** renut_nx_ultimate_base, commit `5c5e409a`, taken 2026-12-25 (`docs/rebasing-a-port-prompt.md`).
- **Stage A (now):** the base's code generator, passes, SDK runtime and build, with this port's own PM4 deko3d renderer
  (`app/src/sims3/`, CMake `SIMS3_PM4_RENDERER`). Renut (stage B) needs Direct3D signatures for XDK 2.0.11626, which the base does
  not have.

## What differs from the base, and why

- **Two modules.** `Sims3.xex` (0x88000000, nearly all of the code) is the generator's entrypoint, so the whole-program passes run on
  it; `default.xex` (0x82000000, the loader the console starts) is the module, linked in by `REXGLUE_SWITCH_LINK_MODULES=ON`.
  `src/sims3/main.cpp` swaps them back at run time: the loader is the main image, `Sims3.xex` the module it loads.
- **Address range.** The game's code is at 0x88290000-0x89261A90. The passes looked for hooked functions at 82xxxxxx / 83xxxxxx
  only: `direct_calls.py`, `leaf_dead_stores.py` and `localize_native.py` take any guest code address now.
- **Exports.** `Sims3.xex` exports 180 functions by ordinal (178 are code); the loader calls them through `XexGetProcedureAddress`.
  The export table holds offsets from the image base, so no pass saw them as called: `leaf_dead_stores.py` (`xex_exports`) does now.
  The entry point comes from the image's PE header instead of the sample game's constant.
- **`tools/sims3_inserts.py`**, after every code generation and before `post_codegen.py`: the null-job guard, and a check that the
  generator's 9 "unresolved" branches are still the two functions proven unreachable.
- **SDK:** `xam_user.cpp` cuts BINARY profile settings to their id's size (the game writes 1024 bytes to 1000-byte settings; the
  base's `pokersmash_profile_binary_limit` would leave them out), `switch_input_driver.cpp` (the cheat menu's buttons),
  `xam_info.cpp` (the menu's language choice), `switch_perf.cpp` (a missing bracket).
- **The register diet** (`non_volatile_as_local`, `elide_lr_stores`, `non_argument_as_local` in `app/renut_config.toml`), with its two
  audited `share_registers` marks in `app/perf_overrides.toml`; `tools/sims3_share_marks_check.py` refuses a wrong one.
- **Off:** the sample game's lists and natives (`RENUT_KATAMARI_SDK_NATIVES`), store cards (`BANJO_GEN_STORE_CARDS=OFF`: this renderer
  does not read them).

## Order of the next steps

1. The register diet on a console, compared with the same build without it at the same clocks.
2. Hot lists from a console profile, promotions, the memory predictor, then PGO and LTO.
3. Renut at XDK 2.0.11626 (stage B).
