# libdragon, patched for Naval Combat Operations

This is DragonMinded/libdragon, `preview` branch, at upstream commit
39d0d6096130836a65710da6730290701d060272 (2026-09-15), with one fix to the GL vertex-loader command (`gl_asm_vtx_loader` in
`src/GL/rsp_pipeline.c`, and its size in `src/GL/rsp_gl_pipeline.S`):

- Unused loader slots are now NOPs. Inside a display list (rspq block) they
  otherwise hold stale memory, which the RSP copies into IMEM and runs; a
  stale BREAK there stopped the RSP ("rspq_next_buffer wait loop timed out").
- The command carries one more NOP word. The RSP loads the 44-byte loader with
  a DMA that the hardware rounds up to 48 bytes, so one extra word lands in the
  alignment slot after `gl_vtx_loader` and is executed. Before, that word was
  whatever followed the command (stale memory in a block), which crashed some
  builds at random ("Invalid overlay", stray triangles). The command is now
  16 + 44 bytes and that word is always a NOP.

Both crashes showed on Ares and the Orion web emulator, depending on what
memory the display lists happened to be built in.

The same change is in the game repo as `patches/libdragon-gl-vtx-loader-padding.patch`.

Build and install the toolchain from this tree:

    export N64_INST=/path/to/n64-toolchain
    ./build.sh            # or: make -j && make install
