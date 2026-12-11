# Small Team Task Management System — Ilya Shabardin

**A local board for small teams, built in C++20 with a Qt Widgets window and a CLI.**

Use the board to see what the team is working on, who owns each task or bug,
and which deadlines have passed. The desktop app saves successful changes
to the same file the CLI reads.

[Open the app](#open-the-app) · [Screenshots](#screenshots) · [Build](#quick-start) · [CLI](#commands) · [Tests](#tests) · [Doxygen](#api-documentation) · [Design](docs/design.md) · [Coursework guide](docs/coursework.md#course-topics)

[![Build and test](https://github.com/M1zyaka/25946_Shabardin.I/actions/workflows/ci.yml/badge.svg)](https://github.com/M1zyaka/25946_Shabardin.I/actions)

## Open the app

Build the program and deploy the Qt runtime before opening
[`start-team-board.cmd`](start-team-board.cmd) on Windows. The launcher starts
the desktop window with the repository as its working directory.

| To do this | Use this control |
| --- | --- |
| Register someone | Select **Team**, then **Add member**. |
| Record new work | Open **New item** and select **Task** or **Bug** before filling in the details. |
| Update or remove work | Double-click its card or row. Removal requires **Delete** and confirmation. |
| Reuse an existing item | Open the saved item and select **Duplicate** to create an unassigned copy in **To do**. |
| Change progress | Drop the card into another column or set **Status** to an available value in the form. |
| Narrow the board | Search by title, description, or ID. Apply status, priority, and assignee filters together. |
| Review assignments | The **Team** tab shows each member's totals by status. |
| Load changes from another process | Select **Refresh board**. |

The window and CLI work offline. By default they read `team-board.db` in
their working directory. Supply `--data FILE` to choose another snapshot and
`--today YYYY-MM-DD` to calculate totals for a fixed day. Both options work
with the Qt executable and the Windows launcher.

## Screenshots

### Board

![Desktop board with workflow lanes, member names, and due dates](docs/images/task-board.png)

### Bug editor

![Bug form showing severity, assignee, deadline, and status](docs/images/bug-editor.png)

## Quick start

Use CMake 3.20 or later, a C++20 toolchain with calendar support, and a Qt
desktop kit compatible with that toolchain. The build needs Widgets and Qt
Test from Qt 6.5 or later. CI uses Qt 6.10.2. To configure only the CLI, pass
`-DTEAM_BOARD_BUILD_QT=OFF`.
[Building with Qt and CMake](https://doc.qt.io/qt-6/cmake-get-started.html)

```sh
git clone https://github.com/M1zyaka/25946_Shabardin.I.git
cd 25946_Shabardin.I
cmake -S . -B build -DQt6_ROOT="<Qt desktop kit>" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Set `<Qt desktop kit>` to the kit directory. For a 64-bit MSVC build on
Windows, a typical path is `C:/Qt/6.10.2/msvc2022_64`. Add the kit's `bin`
directory to `PATH` for the Windows test run.

| Build | Qt app | CLI |
| --- | --- | --- |
| Linux, single-configuration generator | `./build/team-board-qt` | `./build/team-board` |
| macOS, single-configuration generator | `./build/team-board-qt.app/Contents/MacOS/team-board-qt` | `./build/team-board` |
| Windows, Visual Studio generator | `build\Release\team-board-qt.exe` | `build\Release\team-board.exe` |
| Windows, Ninja or MinGW Makefiles | `build\team-board-qt.exe` | `build\team-board.exe` |

To start the Windows build from File Explorer, use the matching kit's
`windeployqt` to copy the Qt libraries and platform plugin beside the Release
executable. Use `build\team-board-qt.exe` in the command below for a
single-configuration generator. [Qt for Windows deployment](https://doc.qt.io/qt-6/windows-deployment.html)

```powershell
windeployqt --release --no-translations .\build\Release\team-board-qt.exe
.\start-team-board.cmd
```

The model and file adapter build as a static library by default. Pass
`-DTEAM_BOARD_BUILD_SHARED=ON` to configure the shared library. For a Windows
desktop deployment with that setting, keep `team_board.dll` beside the app.
With `-DBUILD_TESTING=OFF`, the build skips GoogleTest and Qt Test. A test
build uses an installed GoogleTest package or downloads the pinned v1.15.2
release on first configuration. [GoogleTest CMake quickstart](https://google.github.io/googletest/quickstart-cmake.html)

### Walk through a release

Start in the repository directory and use a new `build/demo.db`. For a
Visual Studio build in PowerShell, set `$app = '.\build\Release\team-board.exe'`
and invoke `& $app` wherever the example calls `./build/team-board`.

```sh
./build/team-board --data build/demo.db member add "Avery Chen"
./build/team-board --data build/demo.db task add "Prepare release notes" high 2026-12-01
./build/team-board --data build/demo.db bug add "CSV export fails" medium 2026-12-02 critical
./build/team-board --data build/demo.db task assign 1 1
./build/team-board --data build/demo.db task move 1 in-progress
./build/team-board --data build/demo.db task list
./build/team-board --data build/demo.db --today 2026-12-02 summary
```

```text
#1 [task] Prepare release notes
  in-progress | high | due 2026-12-01 | assigned to #1 Avery Chen
#2 [bug] CSV export fails
  todo | medium | critical | due 2026-12-02 | unassigned
Board summary for 2026-12-02 (UTC)
  Todo: 1
  In progress: 1
  Done: 0
  Overdue: 1
  Unassigned open: 1
```

## Commands

| Invocation | Result |
| --- | --- |
| `member add NAME` / `member list` | Add someone to the team or display its members |
| `task add TITLE PRIORITY DUE [DESCRIPTION]` | Put a task in the backlog |
| `bug add TITLE PRIORITY DUE SEVERITY [DESCRIPTION]` | File a bug in the backlog with a severity level |
| `task list [--status STATUS] [--assignee ID\|none]` | Display both item types using any supplied filters together |
| `task show ID` | Display the selected work item and its description |
| `task edit ID TITLE PRIORITY DUE [DESCRIPTION]` | Set an item's editable details. Leave out `DESCRIPTION` to clear it |
| `task duplicate ID` | Copy saved details and bug severity into a new, unassigned backlog item |
| `task assign ID MEMBER_ID\|none` | Set the owner or pass `none` to clear the assignment |
| `task move ID STATUS` | Apply a permitted change in workflow status |
| `task remove ID` | Remove an item from the saved board |
| `summary` | Show status totals, overdue work, and unassigned open items |

Use `low`, `medium`, or `high` for priority. For a bug, choose `minor`,
`major`, or `critical` severity. Give deadlines in `YYYY-MM-DD` format or
pass `-` for an undated item. Starting work moves it from `todo` to
`in-progress`. It can then return to `todo` or move to `done`. Reopening
moves a completed item to `todo`.

Open work appears before completed items. Each group puts dated items first,
in deadline order. Higher urgency wins when the date keys match, with the
lowest ID breaking a remaining tie. An open item becomes overdue the day
after its deadline.

Put `--data FILE` and `--today YYYY-MM-DD` ahead of the CLI command. The
current directory and UTC date determine the default snapshot path and
reporting day. Both interfaces obtain the same file lock and save after each
successful change. See [snapshot recovery](docs/design.md#storage) for what
to do after a process is interrupted.

## Tests

Run `ctest --test-dir build -C Release --output-on-failure` to run the
GoogleTest model and storage cases, the CLI round trip, and the Qt Test cases.
The checks cover the workflow, ordering and reports, polymorphic duplication,
snapshot validation, and lock release. Desktop tests use a temporary snapshot
and the offscreen Qt platform. The manual walkthroughs exercise the visible
window. [Manual test scenarios](docs/test-scenarios.md)

## API documentation

With Doxygen installed, run `doxygen Doxyfile` in the repository root or
build the `documentation` target from a CMake configuration that found Doxygen.
The offline API, class diagrams, and manual walkthroughs start at
`build-docs/html/index.html`.

## Repository layout

| Path | Contents |
| --- | --- |
| [`include/team_board/`](include/team_board/) | Headers for the model and snapshot storage |
| [`src/`](src/) | C++ domain rules, file persistence, and console entry point |
| [`src/qt/`](src/qt/) | Qt window, item form, and desktop startup |
| [`tests/`](tests/) | Automated checks for the model, file, CLI, and desktop workflows |
| [`docs/`](docs/) | Architecture notes, manual checks, report guidance, and references |
| [`Doxyfile`](Doxyfile) | Settings for the generated HTML reference |
| [`.github/workflows/ci.yml`](.github/workflows/ci.yml) | Cross-platform CI for Windows, Linux, and macOS |

Fundamentals of Object-Oriented Programming · Novosibirsk State University
