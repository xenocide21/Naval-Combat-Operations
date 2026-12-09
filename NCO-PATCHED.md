# libdragon, patched for Naval Combat Operations

This is DragonMinded/libdragon, `preview` branch, at upstream commit
39d0d6096130836a65710da6730290701d060272 (2026-09-15), with one fix:

- `src/GL/rsp_pipeline.c` (`gl_asm_vtx_loader`): the GL vertex-loader command
  now pads its unused instruction slots with NOPs. Inside a display list (rspq
  block) those slots otherwise hold stale memory, which the RSP copies and
  runs; a stale BREAK there stopped the RSP ("rspq_next_buffer wait loop timed
  out"). The crash showed in the Orion web emulator's N64 core.

The same change is in the game repo as `patches/libdragon-gl-vtx-loader-padding.patch`.

Build and install the toolchain from this tree:

    export N64_INST=/path/to/n64-toolchain
    ./build.sh            # or: make -j && make install
