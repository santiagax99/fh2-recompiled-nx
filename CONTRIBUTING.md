# Contributing

Bug reports with logs, fixes, work on the renderer or the speed, and documents are welcome.

## Before you start

- Read [docs/switch.md](docs/switch.md) for the build and [docs/performance-history.md](docs/performance-history.md) for what
  we tried already.
- Changes that are not about the Switch help more people in
  [FH2 Recompiled](https://github.com/Gabrick75/fh2-recompiled), the project that this one is a fork of. Please offer them
  there first.
- Never commit something that is made from the game: generated code, shaders, converted sound, dumps, PGO profiles, saves
  or game files. `.gitignore` covers the usual places. Look at `git status` before you commit.
- Do not attach or link game files, and do not ask for them. We close such issues.

## Changes

- Write code comments, log messages, documents and commit messages in English. Older code has Portuguese and Spanish names
  and comments from the projects that this one comes from. You do not have to translate them.
- One commit does one thing. The message says what changed and why.
- Put an unfinished idea behind a setting that is off by default, and call it experimental in its description.
- Build the Linux version. If your change can affect the Switch, build that too.
- For speed, measure on a console. Say the clocks of the CPU, GPU and memory, the place, the settings, and the numbers before
  and after. Our own numbers are with the CPU at 1785 MHz and the memory at 1600 MHz. Numbers at the normal clocks are very
  welcome. Two runs of the same build differ by up to 2 fps.
- Say what you tested and what you did not test.

## Licenses

FH2 Recompiled NX is under the [GNU GPL v3](LICENSE). Changes to files in `sdk/` are under the
[BSD 3-Clause license](sdk/LICENSE) of the ReXGlue SDK, so other projects can use them. When you contribute, you agree that
your work has the license of the files that you change. You keep your copyright.

If you bring code from another project, name the project and its license in the commit message and in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Sign off each commit with `git commit -s`. With it you certify the
[Developer Certificate of Origin 1.1](https://developercertificate.org): you wrote the change, or you have the right to
submit it. A GitHub noreply address is fine.

## Forks

Forks are welcome. If you publish builds, give your fork its own name ([TRADEMARK.md](TRADEMARK.md)), ship the license, offer
the source, and never ship the game's files.
