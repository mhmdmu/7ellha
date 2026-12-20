# 7ellha

IT support & ticket management system: C++17, SQLite, terminal UI.
Requirements: [`docs/requirements/PRD.pdf`](docs/requirements/PRD.pdf).

## Build

Needs CMake 3.16+ and a C++17 compiler (on Windows: Visual Studio 2022 with the C++ workload).
Dependencies are vendored in `third_party/` (SQLite 3.55.0, public domain; FTXUI v5.0.0, MIT, with its tests/examples/docs removed). Nothing is downloaded.

```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Binaries land in `build/`: `hellha` (the app) and `hellha_service_tests` (`--case <name>` runs one test).

### Shortcuts

| Linux / macOS / Git Bash | Windows (Developer PowerShell) | Does |
|---|---|---|
| `scripts/dev.sh build` | `scripts\dev build` | configure and build |
| `scripts/dev.sh run` | `scripts\dev run` | build and start the app |
| `scripts/dev.sh test [--case <name>]` | `scripts\dev test [-Case <name>]` | build and run tests |
| `scripts/dev.sh format` | `scripts\dev format` | format code (clang-format 18.1.8, `pip install clang-format==18.1.8`) |
| `scripts/dev.sh check-format` | `scripts\dev check-format` | what CI checks |

Add `--console` (`-Console` on Windows) to use the plain console UI in `build-console/`.

Plain console UI instead of FTXUI (exactly one UI is built per configuration):

```
cmake -S . -B build -DHELLHA_USE_FTXUI=OFF
```

## Run

`scripts/dev.sh run` starts the app. It keeps its data in `hellha.db` in the current folder.

Demo accounts (placeholder, until SeedData and `--reset-demo` land): when `hellha.db` has no users, the app
creates these on first start. Password for all of them: `demo1234`.

| Email | Role |
|---|---|
| `admin_demo@hellha.local` | Administrator |
| `agent_demo@hellha.local` | Support Agent |
| `employee_a@hellha.local` | Employee |
| `agent_inactive@hellha.local` | Support Agent, deactivated (cannot log in) |

Wiring lives in `src/app/AppContext.cpp`; temporary placeholders are in `src/app/Placeholders.hpp`, which is
deleted once AuthService, SystemClock, SeedData and the ticket repositories are merged.

## Layout

| Path | Purpose |
|---|---|
| `include/hellha/` | Contracts: `core/` (Result, Session, Clock), `domain/`, `repo/` interfaces, `service/` (+ permission policy) |
| `src/` | Implementations (`hellha_core`) and the selected UI |
| `src/app/` | Composition root: builds the database, repositories and services at startup |
| `src/ui/` | Screens (`screens/`), plus the two backends in `tui/` (FTXUI) and `console/` |
| `database/schema.sql` | SQLite schema (draft) |
| `tests/` | `hellha_service_tests` |
| `scripts/` | `dev.sh` / `dev.cmd`: build, run, test, format |
| `docs/` | PRD, UI reference and screen designs (`docs/ui/`), UML, [`adding-a-service.md`](docs/adding-a-service.md) |

UI work: read [`docs/ui/API_REFERENCE.md`](docs/ui/API_REFERENCE.md).

## Workflow

One feature per branch (e.g. `feature/HLH-12-short-name`), commits start with the Jira key, PRs need one review and green CI (build, tests, format). No direct work on `main`.
