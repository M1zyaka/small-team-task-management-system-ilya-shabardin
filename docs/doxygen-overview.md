# Team Board reference

Team Board is a C++20 coursework application that keeps a small team's
planned work and defects in one local file. The Qt Widgets window and CLI
operate on that same snapshot.

## API entry points

| Class | Purpose |
| --- | --- |
| @ref team_board::TeamBoard | Stores team members and items and supplies updates, queue queries, and totals. |
| @ref team_board::WorkItem | Defines fields and transition rules shared by tasks and bugs. |
| @ref team_board::Task | Represents planned work. |
| @ref team_board::Bug | Uses a defect's severity as part of its urgency score. |
| @ref team_board::BoardFile | Holds the storage lock and validates or commits the snapshot. |
| @ref team_board::desktop::BoardWindow | Renders the board and team views and applies desktop commands. |
| @ref team_board::desktop::ItemEditor | Captures proposed changes for the window to validate and save. |

![Class diagram of the board, work items, and snapshot readers](team-board-classes.png)

Work begins in **To do**. To finish an item, move it to **In progress** and
then **Done**. Work can return to **To do** from either of those states.

The window reads the current snapshot while holding the file lock. It commits
only after applying every change in the request. Before changing or deleting
an existing item, it also compares the editor's starting values with the saved
values. Duplicating an item uses the same check and adds a new unassigned item
to **To do**, keeping the saved details and concrete type.

The @ref manual_scenarios describe the test setup, actions, and outcomes.
