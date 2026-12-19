# Packaging

How a Zeptar release is built and published, after Verdite1's (verdite-project/verdite1, its `docs/PACKAGING.md`).
A release holds the game and the launcher already built, no game data: the launcher asks the player for their own
disc ([LAUNCHER.md](LAUNCHER.md)).

## The packages

| Package | Made by | Holds |
|---|---|---|
| `Zeptar-VERSION-win-x64.zip` | `scripts/package-windows.sh` (on Windows, llvm-mingw's clang on PATH, as CI's windows job) | `Zeptar-VERSION-win-x64/`: `zeptar.exe`, `zeptar-launcher.exe`, `SDL3.dll`, `README.txt`, `licenses/` |
| `Zeptar-VERSION-win-x64-setup.exe` | `packaging/windows/make-installer.ps1` (Inno Setup, `zeptar.iss`) from the zip | the same, installed per user in `%LOCALAPPDATA%\Programs\Zeptar` (no administrator); Start menu: Zeptar, and Zeptar launcher (`--launcher`) |
| `Zeptar-VERSION-x86_64.AppImage` | `scripts/package-linux.sh` (podman or docker; `packaging/appimage/Containerfile`, Ubuntu 22.04, glibc 2.35) | `zeptar`, `zeptar-launcher` (SDL3 and the C++ runtime linked in), the README and licences; `AppRun` starts the launcher |

Each build is the test builds' optimisation (RelWithDebInfo) without debug info (`-s`), with `-DZEPTAR_VERSION=VERSION`
so the launcher knows its version (its updates; `zeptar-launcher --version` says `Zeptar launcher VERSION`, and the
package scripts check it). The scripts check that the programs need nothing the package does not carry. The
licences (`packaging/licenses.sh`): Zeptar's (MIT), the decomp's (MIT), SDL3, RmlUi, FreeType (FTL), Dear ImGui, Cabin (OFL), cJSON,
Monocypher. `docs/release/README.txt` is the player's README. The
icon (`packaging/appimage/zeptar.svg`) is our own drawing in the F1 menu's colours.

The installer's `AppId` (`zeptar.iss`) is Zeptar's alone: never change it, and never give another port this one.

## The tag is the version

`scripts/version.sh` prints the version: `ZEPTAR_VERSION` when set, else the newest `vMAJOR.MINOR.PATCH` tag HEAD
contains, else 0.0.0. A developer's build (no `ZEPTAR_VERSION`) never updates itself.

## Cutting a release

1. Once: the release key. `scripts/release-sign.sh new-key` makes the private key
   (`~/.config/zeptar-release/release-signing-key.pem`, kept by the owner, never in the repository or on GitHub) and
   prints its public half for `deploy/release-key.pub`, which is committed. Without it no launcher installs an update;
   `scripts/release.sh` and `release.yml` refuse to tag or build a release without it.
2. `scripts/release.sh 0.1.0` tags HEAD `v0.1.0` (above the newest tag; a clean tree). It commits and pushes nothing.
3. `git push origin v0.1.0` starts `.github/workflows/release.yml`: the AppImage, the Windows zip, the installer
   (installed silently and uninstalled as a check), then a **draft** release with every file and `SHA256SUMS`.
4. `scripts/release-sign.sh release v0.1.0` checks that `SHA256SUMS` lists exactly the draft's files, signs it and
   uploads `SHA256SUMS.sig`.
5. Publishing the draft is what players' launchers see (GitHub's `releases/latest`).

`release.yml` started by hand builds the three packages as artifacts and publishes nothing.

## Previews

A build for testers, as Holyland's: `scripts/prerelease.sh` on a pushed branch publishes its HEAD as the rolling
`preview` prerelease, replacing the last one (one preview at a time, links that never change). Each package (the
AppImage, the Windows zip, the installer) is in a zip locked with the `PREVIEW_PASSWORD` repository secret (AES-256),
the same password as Holyland's; the release notes say to ask on the Verdite Project Discord for it.

- It asks by pushing the tag `preview-<commit>`, which starts `release.yml` from that commit on any branch, and the
  job deletes it afterwards. (`gh workflow run release.yml --ref <branch> -f preview=true` also works, once this
  `release.yml` is on the default branch.)
- A prerelease is never GitHub's "latest": no launcher is told about a preview. A preview's own version is the last
  release's tag (0.0.0 before the first), so testers are offered the next release when it is out.
- `preview-cleanup.yml` deletes the preview when a release is published.
- Change the password: `gh secret set PREVIEW_PASSWORD`, then a new preview.

## Not done

- No release has been cut: no key, no tag, and the workflow has not run on the repository.
- The installer was not built here (no Inno Setup on the machine it was written on); the zip was, and a full update
  from a signed test release was run with it (LAUNCHER.md, "Testing").
- The AppImage build was not run.
- macOS, Android.
