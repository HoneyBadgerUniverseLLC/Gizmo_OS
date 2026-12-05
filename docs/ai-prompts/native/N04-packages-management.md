# N04 — package manager and system management

Extend existing GPK1 host pack/inspect/stage/list tools; design native
bounded parser or a compatible versioned binary manifest if JSON parsing
is impractical. Preserve/migrate format deliberately; document compatibility
and FAT 8.3 mapping. SHA-256 detects corruption, not publisher authenticity.
Specify ABI and hardware requirements, versions, dependencies, license,
entry, payload checksum and trusted publisher policy. Validate paths,
lengths and integer arithmetic; reject traversal, duplicate/conflicting
entries and incompatible dependencies. Build offline package media and
a local catalog. Start with inspect/list/run from read-only media; only
after safe-write qualification add transactional install, verify, upgrade,
remove, rollback, backups and interrupted-operation recovery. No silent
overwrite, auto-run, automatic network installation or untrusted code.
Use an opt-in signed repository when support exists; document key handling.
Provide shell pkg commands, dependency checks, package builder, catalog
manager, system settings/status, diagnostics, storage tools and recovery
utilities. Test malformed packages, version conflicts, checksum failure,
media removal, interrupted upgrade and rollback. Package example programs,
games and languages independently of firmware. Extend VS Code tasks to
scaffold/build/test/pack/stage apps and manage catalogs with explicit
deploy approvals; no automatic flash. Preserve release authority.
