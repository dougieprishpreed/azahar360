# Repository Rules

- Keep every compile and link at one or two compiler jobs. Run one build at a
  time and use low priority. Never invoke unbounded `-j`.
- Do not add proprietary Microsoft SDKs, Nintendo firmware, keys, games, or
  system data.
- Use primary-source APIs. Do not invent SDK declarations, add fake SDK
  headers, or rename placeholders to `default.xex`.
- Preserve unrelated edits. Never revert another writer's work.
- Keep `.orchestration/`, `external/`, and generated `build*` directories out
  of commits.
- Keep compile success, host test success, emulator runs, and physical
  hardware validation as separate claims.
- Keep pinned dependency provenance under `docs/evidence/` and the libretro
  header provenance next to the vendored file.
