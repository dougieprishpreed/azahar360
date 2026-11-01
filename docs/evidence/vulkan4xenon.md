# Vulkan4Xenon Audit

Date: 2026-11-01

Repository: <https://github.com/xenosworks/vulkan4xenon>

Pinned commit: `df25dc50e6296d89822626b433f4080db05bccc8`

## Verified Facts

- Licence is MIT (`LICENSE:1-20`).
- It implements a Vulkan 1.0 subset and claims no conformance
  (`docs/SUPPORT.md:6-10`).
- Graphics and compute entry points appear in the exported table, but compute
  is explicitly refused: `vkCreateComputePipelines`, `vkCmdDispatch`, and
  `vkCmdDispatchIndirect` return feature-not-present behavior
  (`docs/SUPPORT.md:27` and `docs/SUPPORT.md:40-49`). The queue has graphics
  only because Xenos has no compute stage (`docs/SUPPORT.md:58-60`).
- Descriptor sets and render passes are implemented
  (`docs/SUPPORT.md:29-31`). Render-pass support covers up to eight subpasses
  and eight attachments at 1, 2, or 4 samples (`docs/SUPPORT.md:314-322`).
- Shader bundle lookup is offline-capable, but cache misses compile SPIR-V on
  console through xost (`docs/SUPPORT.md:91-108`). A filesystem shader cache
  can retain compiled programs (`docs/SUPPORT.md:103-108`).
- The supported format table includes the common RGBA/BGRA8, D24S8, RGB565,
  A1RGB5, fixed-point, contiguous BC, and float formats
  (`docs/SUPPORT.md:792-808`).
- Storage buffers, texel buffers, input attachments, cull distances, and
  compute are absent (`docs/SUPPORT.md:883-890`).
- The device implements one graphics queue and no GPU page table or sparse
  binding (`docs/SUPPORT.md:53-60`).

## Geometry Shader Scan

A bounded case-insensitive search of `docs/`, `src/`, and `include/` for
geometry shader names found no implementation. This agrees with the hardware
constraint and is recorded as **not supported** for planning.

## Implications

The plan's earlier assumption that shader compilation might be offline-only
is corrected: on-console compilation exists in this version. The remaining
question is coverage and performance for Azahar-generated PICA shaders.

The software renderer remains the first graphics bring-up path. Vulkan work
must account for no geometry stage, no compute/storage buffers, restricted
resource layouts, and the 64-register shader split. None of these
Vulkan4Xenon capabilities has been exercised by this foundation's host tests.
