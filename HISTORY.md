# noui Release History

## v0.1.9

- chore(package): bump pinned Nolang compiler to v0.4.49

## v0.1.8

- feat(ci): expand demo matrix to 6 platforms (darwin/linux/windows × amd64/arm64)
- feat(build): cross-build darwin/amd64 via Apple clang and windows/arm64 via SDL3 VC.zip
- docs(readme): update release assets to 6-platform matrix with per-arch runtime DLLs

## v0.1.7

- fix(ci): copy SDL3 runtime DLLs with correct mingw path for Windows demo

## v0.1.6

- fix(ci): resolve Windows cross-build SDL3/zlib library paths, publish runtime DLLs

## v0.1.5

- fix(ci): build only zlibstatic on Windows to avoid missing windres

## v0.1.4

- feat(ci): cross-build darwin/linux/windows demos via zig, publish 6 assets
- feat(build): add build-cross.sh for SDL3/ttf/zlib source cross-compilation
- docs(readme): document 3-platform demo assets and backend limitations

## v0.1.3

- feat(release): publish platform-independent noui-ast.zip for `no add` consumers
- docs(readme): document importing noui as a Nolang dependency via `no add`
- chore(package): fill in repository metadata and pin compiler to v0.4.44
- feat(sync-agents): add Makefile target and remote sync script for agents
- docs(skills): refresh nolang app/core skills with std and syntax notes
- chore(gitignore): ignore dist-release, tmp and sync manifest files

## v0.1.2

- fix(release): repair PATH override that broke macOS asset build step

## v0.1.1

- feat(release): attach darwin/arm64 shim static libs and demo binary as release assets
- ci(release): build shim + demo on macOS runner with sha256 checksums

## v0.1.0

- feat(noui): migrate 88-stage GPUI-style UI kernel from nolang into standalone repo
- feat(ui): add component library, declarative view layer and SDL3 shim backends
- test(noui): add ~150 headless tests with frame-gate runner
- ci: add setup-nolang action and macOS headless test workflow
