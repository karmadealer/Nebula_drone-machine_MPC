# CLAUDE.md — Nebula

Nebula is a drone synth VST2 for Akai MPC (manufacturer KD), built with the MPC Plugin SDK two folders up (read the
SDK's `AGENTS.md` for the build, test and install workflow and its hard rules).

Before changing code here, read [ARCHITECTURE.md](ARCHITECTURE.md): which engine owns what, the order a block runs
in, and the rules every change follows (one owner per piece of state, no engine includes another, only Nebula
reads the host parameters, no allocation or `virtual` in the audio path, files under ~800 lines, CRLF sources).

- A new feature: first decide which engine owns it (rule 13). New parameters only at the end (`NebulaParams.h` plus
  the snapshot row); the NEBX project format changes only through `NebulaStateCodec.h` with a new schema number.
- A refactoring commit changes no sample: `regress`, `regressq`, `scenregress`, `stateregress` bit-identical,
  plain and `-mcpu=x86_64_v3`, `bench` ≤ 1.02 (see [tests/README.md](tests/README.md)).
- Version history: [HISTORY.md](HISTORY.md) (technical) and [CHANGELOG.md](CHANGELOG.md) (for players); how a
  feature works: [README.md](README.md) and [docs/engine-notes.md](docs/engine-notes.md).
- Sources are CRLF: edit with the editor tools, never `sed -i`; check `git ls-files --eol` before committing.
- Nothing is pushed, tagged or installed on an MPC unless the user asks.
