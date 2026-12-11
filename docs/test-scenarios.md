# Manual test scenarios {#manual_scenarios}

## Setup

Build the app and check CTest. For the walkthrough, launch it from the
repository with a fresh board file and a fixed reporting date. Scenario 5
uses that file from both interfaces.

```powershell
.\start-team-board.cmd --data build-qt/manual-board.db --today 2026-09-10
```

You can also pass these options directly to the Qt executable for your
platform. Create the parent folder before choosing a new path.

## 1. Create, assign, and edit a task

1. On the **Team** tab, choose **Add member**, enter `Mira`, and confirm.
2. Switch to **Board** and open the **New item** form with **Task** selected.
3. Name the task `Plan release`. Select **High**, set the deadline to
   `2026-09-09`, assign it to Mira, and press **Create task**.
4. Open the card with a double-click and save the title `Review release`.
5. Select **List** and open the row for the same task.

Verify the title in both views and check that the task is in **To do** with
high priority and Mira as its assignee. **Overdue** shows 1. The team tab
counts one **To do** item for Mira.

## 2. File a bug and filter the board

1. Start a **New item** and change the type to **Bug**. Set severity to
   **Critical**.
2. Save `Login failure` with the description `Occurs after a timeout.`
   Use the default priority and leave the deadline blank.
3. Enter `TIMEOUT` in the search box and check **Columns** and **List**.
4. Clear the query. Combine the **Unassigned** assignee filter with the
   **Done** status filter, then reset both.

The search returns the bug alone in each view. Opening the bug shows
**Critical** severity. Combining **Unassigned** and **Done** returns zero
items. Mira still owns the original task.

## 3. Move, complete, and reopen a task

1. In **Columns**, try dropping `Review release` from **To do** into **Done**.
2. Move the card from **To do** to **In progress**.
3. Open its form and save a status of **Done**.
4. Reopen the form and return the task to **To do**.

The first drop leaves the card where it started and displays a status message.
The move to **In progress** succeeds. Completing the task removes it from
the overdue total. Returning it to the backlog counts it as overdue again.

## 4. Reject a blank title and confirm deletion

1. Try to save a **New item** with an empty title. Observe the validation
   message and close the form.
2. Open `Login failure`, select **Delete**, and choose **Cancel**.
3. Request deletion again and confirm with **Yes**.
4. Restart the window with the same snapshot path.

The blank form stays open on validation and the board gains no item.
Cancelling leaves the bug on the board. Confirmation removes it from both
views. After restart the task and its assignment are still visible, and the
bug remains deleted.

## 5. Share a snapshot with the CLI

1. Open the editor for task 1 on the board from the preceding scenarios.
2. Keep the form open while running this command from the repository root.

```powershell
.\build-qt\team-board.exe --data build-qt/manual-board.db task edit 1 "Edited from CLI" high 2026-09-09
```

3. In the still-open form, enter a different title and try to save.
4. Close the form after the conflict. Choose **Refresh board**, reopen task
   1, set its title to `Edited in Qt`, and save.
5. Read the resulting item through the CLI.

```powershell
.\build-qt\team-board.exe --data build-qt/manual-board.db task show 1
```

The first save reports that the item changed and preserves the CLI edit.
Refreshing shows `Edited from CLI`. The final command reports `Edited in Qt`
with the original assignee.

## 6. Duplicate an item and edit the copy

1. Create a **Bug** with a title, description, and **Critical** severity.
   Assign it to Mira, save it, and move it to **In progress**.
2. Open the bug, change its title in the form, and select **Duplicate**
   before saving the form. Close the editor with **Cancel**.
3. Open the newly created card in **To do**. Confirm that it has a new ID and
   the original saved title, description, priority, and severity. Its assignee
   is **Unassigned**.
4. Give the copy a new title and save. Verify that the original remains in
   **In progress** with its original title and assignee.
