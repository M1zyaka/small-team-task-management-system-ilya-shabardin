# System design

## Problem and scope

The board answers three questions for a small team. It shows the work that
remains, the person responsible for each item, and the deadlines that have
passed. Each file holds one board for a local workstation or a single team
coordinator. Member IDs identify assignees and distinguish people with the same
display name. Remote synchronization, accounts, access control, and audit
history fall outside the system's scope.

GitHub Issues ties assigned work to a repository. Trello organizes work as
cards in lists. Team Board takes the idea of a shared, filterable queue from
these tools and records ownership separately from workflow state. A shared
snapshot lets the desktop app and CLI exercise the same workflow rules.
[GitHub Issues documentation](https://docs.github.com/en/issues/tracking-your-work-with-issues/learning-about-issues/about-issues) · [Trello board basics](https://trello.com/en/guide/trello-101)

## Mathematical model

Let *M* be the collection of members and *W* the collection of work items.
Each collection uses its own positive IDs. An item has a title, description,
status, and priority. The assignee is either absent or a member of *M*. A
deadline, when present, is a valid Gregorian date. Bugs also record severity.
Creation puts an item in `todo` with no assignment in the model. The desktop
app can then assign it in the same save operation.
Duplication copies the saved details and concrete type, including bug
severity. The new ID starts unassigned in `todo`.

Table 1 gives the four allowed transitions in the three-state workflow.

Table 1 — Work item transitions

| Source | Allowed destinations |
| --- | --- |
| `todo` | `in-progress` |
| `in-progress` | `todo`, `done` |
| `done` | `todo` |

An item must enter `in-progress` before completion. Reopening sends completed
work to the backlog so the team can plan it again. The model checks the
current and requested states before applying each move.

The routes back to the backlog allow rework. Saha and Chaparro documented
repeated steps during issue resolution in Firefox. Neyzov and Kuzmin describe
automata as a way to express behavior through states. A fixed table captures
all of Team Board's transitions because the workflow has only three states.
[ICSE case study](https://doi.org/10.1109/ICSE55347.2025.00241) · [Automata-based model](https://doi.org/10.7868/S3034584726040097)

A query combines its status and assignment criteria. Status checks equality
with a requested state. Assignment can be unrestricted, limited to a known
member ID, or restricted to unassigned items. For an item *w*, the board orders
work by the following key in ascending lexicographic order.

```text
(is_done(w), has_no_deadline(w), deadline_or_epoch(w), -urgency(w), id(w))
```

Low, medium, and high priorities contribute 1, 2, and 3. That contribution is
the entire urgency score for a task. A bug adds 1, 2, or 3 for minor, major,
or critical severity. These weights encode the project's ordering policy.
Among items in the same completion and deadline group, a critical bug with
medium priority sorts before a high-priority task. The ID makes the order
deterministic even when all other fields match and makes a stable sort
unnecessary.

For reporting date *d*, overdue work is any open item whose deadline precedes
*d*. Open work includes both `todo` and `in-progress`. The unassigned-open
total counts this same set of states and requires an empty assignee field.
An item due on *d* becomes overdue starting the following day.

## Object-oriented structure

Figure 1 maps the domain classes, their ownership relationships, and the
factory methods that restore work items from a snapshot. [PlantUML source](class-diagram.puml)

![Class diagram of the board, work items, and snapshot readers](images/team-board-classes.png)

<p align="center">Figure 1 — Domain classes and snapshot storage</p>

- **Encapsulation.** The fields and status changes live inside `WorkItem`.
  `TeamBoard` checks member references and provides read-only item access.
  `WorkItem::move_to` applies the workflow rule.
- **Inheritance.** `Task` and `Bug` build on the same field validation and state
  transitions. Severity is a field of the bug subclass.
- **Polymorphism and Template Method.** A collection of
  `std::unique_ptr<WorkItem>` can hold both types. `WorkItem::urgency()` combines
  priority with the virtual `urgency_bonus()` step. A task returns zero from
  that step, and a bug returns its severity. The base destructor is virtual.
- **Copy and move.** `TeamBoard::duplicate` calls the source item's virtual
  `clone` and resets the identity, status, and assignment before insertion.
  The concrete copy constructor copies the fields by value. Moving a board
  transfers ownership of its members and items to the caller.
- **Composition and resource ownership.** A `TeamBoard` owns members and
  work items. `BoardFile` manages the directory lock with RAII.
  Its destructor releases the lock on normal exit and during exception unwinding.
- **Factory Method.** A record reader parses shared snapshot fields and
  delegates construction to a virtual `create` hook. `TaskRecordReader`
  constructs a task. `BugRecordReader` reads severity and constructs a bug.

Related code is in the [domain interface](../include/team_board/model.hpp),
[model implementation](../src/model.cpp), and [persistence implementation](../src/storage.cpp).

## Algorithms and data structures

Separate `std::map` collections index members and work items by ID. They allow
logarithmic lookup and support duplicate-ID checks when a snapshot is loaded.
A contiguous list would need a scan or an additional index for those lookups.
The transition check compares at most four fixed state pairs and takes
constant time.

To list work, the model scans *n* items, keeps pointers to the *k* matches, and
sorts those pointers with `std::ranges::sort`. Its running time is
O(n + k log k), with O(k) space for the result. Checking a specific assignee
adds one O(log m) lookup for *m* members. Summary counting uses O(n) time and
O(1) extra space by accumulating totals in one pass. Each named assignee
displayed by the CLI requires a separate O(log m) lookup.

## Storage

The first line of the snapshot is `TEAM_BOARD 1 NEXT_MEMBER_ID NEXT_ITEM_ID`.
The body has one `MEMBER`, `TASK`, or `BUG` record per line and closes with
`END`. The writer uses `std::quoted` for text and a dash for an absent assignee
or deadline. Persisted counters keep deleted IDs from being allocated again.
The reader checks the version, fields, dates, status names, unique IDs, and
assignment targets before returning a board.

An operation obtains a directory lock next to the file. To commit a change,
the writer closes a staging file in the lock directory, then renames that
file over the previous snapshot. A CLI command reports success after the
rename. A read or failed validation leaves the committed bytes in place. If
a process is killed, stop all processes using the board before clearing a
leftover `.lock` directory and its staged `pending.db`. The main file contains
the committed data. This local filesystem protocol provides no network
locking, recovery from a stale lock, or power-loss durability guarantee.

For *m* members and *n* items, decoding a snapshot takes up to
O(m log m + n log n + n log(m + 1)) map operations in addition to parsing the
file. Writing traverses the members and sorts the items, costing
O(m + n log n) plus I/O. Indexed queries and stronger recovery would favor a
database such as SQLite for larger data sets. For a small board, the snapshot
keeps the format easy to inspect. [SQLite transaction documentation](https://sqlite.org/lang_transaction.html)

## Desktop application

The Qt window offers status columns and a table using the same model order.
Its column layout and assignee filters draw on Kanboard.
[Kanboard](https://kanboard.org/)

| Component | Role |
| --- | --- |
| `team-board-qt` | Parses the snapshot and reporting-date options before starting the Qt event loop. |
| `BoardWindow` | Presents the board and team, applies edits, and reloads the snapshot on request. |
| `ItemEditor` | Collects item details and reports failures. Available status changes come from `WorkItem::can_move_to`. |
| `BoardFile` | Locks the snapshot while reading or committing changes. |

The window locks and loads the latest snapshot before invoking model operations.
A successful update is committed once, after all changes pass validation.
On a failed validation or write, the open form retains its input and shows
the error. Updates and deletion also check the original form values against
the latest saved fields so a stale editor cannot overwrite another process's
changes. Use **Refresh board** to read changes from the CLI or another window.
Qt Widgets supplies the dialogs, views, and drag-and-drop events.
[Qt Widgets documentation](https://doc.qt.io/qt-6/qtwidgets-index.html)

## Verification

The [automated cases](../tests/) check allowed and rejected transitions,
combined filters, ordering ties, Gregorian dates including leap day, and
overdue totals. The CLI script starts a fresh process for each command to
check changes after reload and compare the file before and after a rejected
operation. The storage test exercises lock ownership, quoting, counters,
and reconstruction of concrete item types.

The GoogleTest fixture gives each snapshot test an isolated directory and
checks that the file lock is released at scope exit. Qt Test exercises
creation, editing, duplication and deletion, filtering, valid and
invalid moves, and concurrent edits. The manual scenarios cover the visible
application and the shared CLI snapshot.
