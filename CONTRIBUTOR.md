# Contributor Guide

This document describes the release process and how changes are recorded.

All notable changes to Cutefish Font Manager are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## Release Rules (for maintainers and AI agents)

Read this section before touching the project version. These rules are binding
for any AI agent working on the repository.

1. **Never bump the version without explicit confirmation.** Propose the target
   version and the reason (patch, minor, or major) first, then wait for the
   maintainer to approve it.
2. **Create a version branch** named `vX.Y.Z` from `stable` after the version is
   confirmed. Do not do version work directly on `stable`.
3. **On the version branch**, do all of the following:
   - set `project(... VERSION X.Y.Z ...)` in `CMakeLists.txt`;
   - add a `## [X.Y.Z] - YYYY-MM-DD` section to this file and move the relevant
     `[Unreleased]` entries into it;
   - build and test locally.
4. **Do not push** the branch until the maintainer confirms the local build and
   behavior are good.
5. **After confirmation**, push the version branch. CI builds the packages and
   creates or updates a **draft** GitHub release for `vX.Y.Z` with the `.deb`
   and `.AppImage` attached.
6. **Review and publish** the draft release manually on GitHub.
7. **Merge** the version branch back into `stable` once the release is
   published.
8. All project content (code comments, documentation, workflow text, commit
   messages) must be written in **English**.

Version changes are detected by the CI workflow: when `VERSION` in
`CMakeLists.txt` differs from the previous commit, a draft release for that
version is created automatically.

## [Unreleased]

<!-- Entries for the next version go here. -->

## [1.1.1] - 2026-11-30

### Changed

- Font badges read scope first, then type, then license: `User` / `System`,
  category, spacing, license.

### Fixed

- The window keeps a minimum width so the sidebar, font list, and preview
  badges and controls never spill outside it.
- The classification test finds the toolkit library in packaging builds, so CI
  passes on version and release branches.

## [1.1.0] - 2026-11-30

### Changed

- Font classification now falls back to the OS/2 PANOSE data and family-name
  heuristics when `sFamilyClass` is unset, which is the case for most fonts.
- Classification reads each font file once instead of twice, so the first scan
  is faster.
- The category and license badges show a pencil and open their override menus
  when clicked.
- License and category changes ask for confirmation before they are applied,
  since they affect how the font is grouped.
- Sidebar groups (Sources, Collections, File Types, License, Open Repositories)
  collapse and expand from a chevron on their header.
- Flattened the `app/` directory into the repository root (`src/`,
  `CMakeLists.txt`, `assets/icons/`, `docs/`).
- Renamed `icon.vector` to `icon.pdf` because it is a PDF document.
- Moved design notes to `docs/DESIGN.md` and screenshots to
  `docs/screenshots/`.
- Declared `cutefish-toolkit` as a proper submodule with `.gitmodules`,
  tracking upstream `main`.

### Added

- Background font preview cache for online repositories
  (`src/font_preview_cache.*`).
- Variable font collection in the sidebar, detected from the `fvar` table.
- Hand Written font category.
- Other collection for fonts whose category cannot be detected.
- Fixed width override, so a font detected as monospace can be marked
  proportional and the other way round.
- Classification test target (`tests/classification_test.cpp`), also run in CI.
- Automatic pruning of preview cache files older than 30 days.
- Manual license and font category overrides per family, saved in the user
  config.

### Fixed

- Heap-use-after-free when clicking sidebar collection or repository rows.
- Crash in the glyph grid when a font covers control separators or
  noncharacters (for example U+2028).

### Removed

- Accidentally committed binary from the repository.
- Unused `probe.cpp` utility.
- Dead classification helpers (`allCategories`, `sampleCharacters`,
  `glyphCount`, `scopeName`, `faceIn`).

## [1.0.0] - 2026-11-29

### Added

- Installed font browser with OS/2 `sFamilyClass` categories, scope
  (User/System), and file-type filters.
- Live specimen and waterfall preview with adjustable size.
- Unicode glyph coverage grid.
- Local and drag-and-drop font installation to user and system directories.
- Move font families between User and System scopes.
- Single-prompt Polkit authentication for bulk install, remove, and move.
- Google Fonts catalog and custom GitHub font repositories.
- Automated `.deb` and `.AppImage` packaging.
