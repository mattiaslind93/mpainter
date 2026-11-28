# mPainter

mPainter is a GPL-3.0 3D texture painting application by Mattias Lind. It runs a Qt 6.8.3 workspace and Blender 5.2 in one process. The host app in `native/host/` is built inside Blender's own CMake build through Blender patch 0001. Customers buy builds on Gumroad, so every rule below protects a paid release.

This file is the context for every agent and new contributor. The restructure plan this branch follows (phases 1 to 7) lives on the docs/restructure-plan branch; `docs/architecture/source-layout.md` describes where the code is today.

## Hard rules

1. The version lives only in `pyproject.toml`. CMake reads it into `BTS_PRODUCT_VERSION`.
2. Every platform builds from the same commit on `main`. No long-lived platform branches.
3. A feature is done when it builds and passes the tests on Linux, Windows and macOS.
4. Blender sources change only through numbered patches in `third_party/blender/patches/`. A patch applies to every platform.
5. No fix stays local. Push it to a branch and open a PR the same day.
6. Production code never includes test or demo harness code. Harness code lives in `native/harness/`.
7. Only `native/host/blender/` may include Blender headers. Files elsewhere that still do are being moved there; `mp check` counts them and the count may only go down (`scripts/verify/blender-ratchets.json`).
8. Nothing reaches `main` without green checks on every platform.
9. Nothing reaches Gumroad without Mattias's approval.

## Map

| Path | What it holds | Own AGENTS.md |
|---|---|---|
| `native/host/` | The application, in domain folders (`app/`, `blender/`, `painting/`, `layers/`, `gpu/`, `ui/`, ...) | yes |
| `native/harness/` | Test, demo and proof code that `main()` still calls; leaves the release build later | yes |
| `native/tests/` | Unit tests, plain `assert` programs named `*_test.cc` | yes |
| `native/spsm/` | Standalone `.spsm` reader (HDF5 and LZ4) | no |
| `native/sbsar_metadata/` | Standalone SBSAR metadata reader, not part of the host build | no |
| `native/build-pins.json` | Blender commit, Qt version and toolchain pins | no |
| `scripts/` | Build, package, test and gate scripts, and `mp.py` | yes |
| `scripts/cross-windows/` | Windows x64 cross-build from Linux | yes |
| `third_party/` | Blender patches and OptiX headers | no |
| `packaging/` | Platform metadata templates (desktop file, metainfo, rc, Info.plist) | no |
| `assets/` | Shipped assets: branding, theme, meshes, environments, masks | no |
| `docs/` | Human documentation: `docs/contributing.md`, `docs/architecture/`, `docs/building.md` | no |

## Common commands

| Task | Command |
|---|---|
| Fetch and patch Blender | `python3 scripts/prepare-blender.py ../build/blender` |
| Configure and build (Linux) | `python3 scripts/build.py --blender ../build/blender --build ../build/linux --qt <qt-root>` |
| Full CPU test suite | `cmake --build <build> --target bts-cpu-check` |
| Focused release checks | `cmake --build <build> --target bts-release-check` |
| Repository gates | `python3 scripts/mp.py check` |
| Move host files into a domain | `python3 scripts/mp.py move <folder> --list <file>` |
| Regenerate the generated docs | `python3 scripts/mp.py docs` |
| Check the agent docs | `python3 scripts/verify/check_agent_docs.py --root .` |

`scripts/build.py` refuses macOS until the Metal port is merged.

## Platforms

- Linux x86_64 builds on Bazzite in the `bts-build` distrobox.
- Windows x64 builds on Bazzite with the clang-cl cross-build in `scripts/cross-windows/`. It is tested in a Windows 11 VM with emulated graphics. There is no real Windows machine.
- macOS arm64 builds and signs on the Mac Studio. The Metal port is not on `main` yet.

## How work is done

- Coder manages the work and starts Claude and Codex workers. A worker gets one task, on one platform, in one worktree, on one branch.
- Commits, branches, pull requests and comments follow `docs/contributing.md`.

## Language

mPainter is open source, so anyone must be able to read the project. Write all of the following in English:

- GitHub text: issues, pull request titles and descriptions, commit messages, review comments, releases and release notes
- Code and in-repo docs: comments, identifiers, documentation, README files, log messages, and UI strings that are not translations

Reports and chat to Mattias or the project owner may be in Swedish.

Do not mass-rewrite existing Swedish text. When you already touch a file, rewrite any Swedish in that file to English, except reports and chat meant for Mattias.

## Known stale docs

`docs/building.md` still names an old version and says `bts-cpu-check` runs the focused release tests. Trust `pyproject.toml` and `native/host/CMakeLists.txt` over it until it is split per platform.

<!-- standards-managed:start -->
# Globala arbetsregler

Gäller i varje projekt under `~/dev`. Mer specifika projektregler i samma `AGENTS.md` går först.

## Ta reda på, sedan fråga

Om svaret finns i koden, loggar, dokumentation eller det körande systemet: läs det. Fråga bara om beslut som är Mattias, eller om sådant du inte kan veta.

## Verifiera på riktigt

Innan du säger att något är klart: nämn vad du ska observera (appen visar X, endpointen returnerar Y, filen innehåller Z). Kontrollera varje punkt. "Testerna går igenom" eller "exit 0" räcker inte som enda bevis. Om du inte kunde kolla något, skriv "inte verifierat".

## Bygg inte vidare på en dålig första design

Om samma ansats får upprepade fixar: stanna, skissa det enklaste från målet, och säg om den ska ersättas eller behållas.

## Destruktiva steg visas först

Innan du raderar, skriver över, force-pushar eller gör reset: visa vad som går förlorat och vänta på ja. Om du råkar förstöra något, säg det i nästa meddelande.

## Skriv vanligt

Svenska, kort och rakt. Inga tankstreck (em-dash). Inga avslutande "sammanfattningsvis" eller påklistrad moral. Konkreta, sanna detaljer. Lämna öppet när det är öppet. Följ `writing/mansklig-text-guide.md` (vardag: avsnitt 4). När du skriver i Mattias namn: `writing/mattias-skrivstil.md` går först.

## Små steg på en branch

Arbeta aldrig rakt på `main` eller `master`. Ett ämne per branch. Du öppnar PR, du mergar aldrig själv. Mattias mergar.

## PR

Beskrivningen börjar med `## Proof` (vad som kördes och vad som sågs, nyast överst), sedan `## What and why`, sedan `## Open for Mattias` för beslut som är hans. En review av en färsk agent före merge. En extra runda bara om något blockerar.

## Session close

Om passet ändrade något verkligt: uppdatera `JOURNAL.md` och `TODO.md` i samma commit. Hoppa över för rena frågor.

## Subagenter

Bara för oberoende parallellt arbete, stor läsning där bara slutsatsen behövs, eller en opartisk review. Namnge alltid modellen.

## Design

Appar, webb, dokument och slides följer `design/mattias-tech-design/` om projektet inte har ett eget designsystem.

## PersonalOps

När uppgiften gäller den här datorn, personliga filer, Dokument, Mail, Påminnelser, bakgrundsappar eller lagring: läs först PersonalOps `AGENTS.md`. Det är en karta, inte ett tillstånd att ändra systemet.
<!-- standards-managed:end -->
