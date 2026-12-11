# Coursework guide

Team Board was built for the Fundamentals of Object-Oriented Programming
course at Novosibirsk State University. The mapping below uses the 2025
guidelines for second-year Applied Artificial Intelligence students.

## Traceability

| Coursework requirement | Where the repository addresses it |
| --- | --- |
| §1.1 — Working C++ program | [Desktop launch](../README.md#open-the-app), [build and sample workflow](../README.md#quick-start) |
| §1.1 — Problem and related tools | [Scope and design context](design.md#problem-and-scope) |
| §1.1 — Justified mathematical model | [Workflow, assignments, ordering, and overdue rule](design.md#mathematical-model) |
| §1.1 — Encapsulation, inheritance, and polymorphism | [Domain classes and diagrams](design.md#object-oriented-structure) |
| §1.1 — Algorithms, structures, and patterns | [Complexity analysis](design.md#algorithms-and-data-structures), [Template Method and RAII](design.md#object-oriented-structure) |
| §1.1 — Results and conclusions | [Automated checks](design.md#verification), [desktop scenarios](test-scenarios.md), and the [Doxygen reference](../README.md#api-documentation) support an evaluation of the implementation |
| §§2.3, 3.3 — Literature study | [25 candidate references](references.md), including 2025 and 2026 publications, ICSE papers, and articles from a Level 1 journal |
| §§2.1, 2.2 — Topic and plan approval | Discuss the question and proposed report outline with the supervisor |
| §§3.1–3.3 — Written report formatting | [Report preparation notes](#report-assembly-checklist) |
| §4.1 — Defense and demonstration | [Seven-minute demo plan](#defense-rehearsal) |

## Course topics

This map follows the local classwork for sessions 1–3 and the supplied slides
for sessions 4–13. Each row points to a source file that exercises the topic.

| Session | Topic in Team Board | Code |
| --- | --- | --- |
| 1 | Formatted console and stream output, branching, fixed-size state tables, and random names for isolated test directories | [CLI](../src/main.cpp), [model](../src/model.cpp), [storage fixture](../tests/model_tests.cpp) |
| 2 | Separate declarations and definitions, overloads for enum names, references and values, explicit `std::` qualification | [Public header](../include/team_board/model.hpp), [model](../src/model.cpp) |
| 3 | `std::map` indexes by ID, `std::vector` for ordered results, type inference, non-owning views and `std::unique_ptr` ownership | [Model and ownership](../include/team_board/model.hpp), [filtering](../src/model.cpp) |
| 4 | `std::ranges::sort` orders results, `find` and predicate searches validate input, `std::accumulate` calculates totals with a date capture, and function pointers dispatch CLI commands | [Model algorithms](../src/model.cpp), [CLI command table](../src/main.cpp) |
| 5 | CMake targets link the CLI and Qt to the same static or shared core. CTest discovers GoogleTest cases using `ASSERT_*` and `EXPECT_*` | [CMake configuration](../CMakeLists.txt), [tests](../tests/model_tests.cpp) |
| 6 | Constructors enforce item and board invariants. Duplication invokes the concrete copy constructor. Assigning a `Details` value updates the editable fields after validation | [Classes](../include/team_board/model.hpp), [duplicate and edit](../src/model.cpp) |
| 7 | Const getters, static transition and enum tables, `UsageError`, stream and equality operators, and specialized `EnumNames` templates. Validation precedes mutation | [Model](../src/model.cpp), [snapshot operators](../src/storage.cpp), [CLI](../src/main.cpp) |
| 8 | Explicit move operations transfer the board's owning containers from storage to the UI. A GoogleTest fixture creates and cleans up an isolated snapshot directory | [Move operations](../include/team_board/model.hpp), [Qt apply](../src/qt/board_window.cpp), [SnapshotTest](../tests/model_tests.cpp) |
| 9 | `TeamBoard` is a friend of `WorkItem` and owns its items. The result of `list` refers to board-owned items. `Details` defines a friend comparison for detecting concurrent edits | [Relationships and friendship](../include/team_board/model.hpp), [Qt stale editor check](../src/qt/board_window.cpp) |
| 10 | `Task` and `Bug` initialize their base through a protected constructor and use public inheritance, private data, and `final` | [Class declarations](../include/team_board/model.hpp), [constructors](../src/model.cpp) |
| 11 | Deleted assignment protects work-item identities. Override hooks are private, and the PlantUML diagram shows their visibility and relationships | [Special member functions](../include/team_board/model.hpp), [PlantUML source](class-diagram.puml) |
| 12 | Abstract `WorkItem`, virtual destructor, virtual urgency and cloning, overrides, and generated class and API documentation | [Polymorphic model](../include/team_board/model.hpp), [Doxygen](../README.md#api-documentation) |
| 13 | Factory Method restores tasks and bugs. `ItemRecordReader::read` parses the common fields and calls the virtual `create` implemented by each concrete record reader | [Snapshot restoration](../src/storage.cpp) |

Tasks and bugs share a single base and remain substitutable for `WorkItem`.
Independent capabilities live in composed objects. Standard containers and
smart pointers handle storage and destruction of their owned resources.

## Report outline

The project asks how a small team can track who is responsible for work,
prioritize the queue, and apply consistent rules for moving items through
the workflow. Its practical goal is a C++ board that stores assignments,
enforces allowed transitions, and identifies overdue work.

1. **Introduction.** Define the intended users, the problem, the objective,
   and the tasks needed to reach it. Agree on the topic and plan with the supervisor.
2. **Materials and methods.** Compare relevant trackers. Describe the
   assignment relation, allowed transitions, and urgency score. Explain
   the class design, member and item indexes, and snapshot format.
3. **Implementation and results.** Explain how the desktop app and CLI use
   the shared model and file adapter. Run CTest and the README walkthrough.
   Record the environment, predicted and observed results, and what happens
   when a move is rejected.
4. **Conclusion.** Compare the observed behavior with the original objective.
   Discuss what the one-board-per-file design means for the intended team.
5. **References and appendices.** Cite the sources used in the report. Put
   supporting evidence, large figures, and lengthy test output in appendices
   when they help explain the results.

## Report assembly checklist

- Follow Appendix 1 of the NSU guide for the title page. Include the student's
  name and group, the supervisor's name and credentials, the city, and the
  year. Place the contents on page 2. The recommended 15–25 printed pages
  cover the body of the report and exclude appendices.
- Print on one side of A4 portrait pages. Set margins to 30 mm on the left,
  20 mm at the top and bottom, and 10 mm on the right. Use justified black
  Times New Roman at 14 pt, with 1.5-line spacing and a 15 mm first-line indent.
- Start visible page numbering at the introduction (page 3) and continue
  through the references. Place the number at the lower right. The title
  page, contents, and appendices carry no visible number.
- Use centered bold 14 pt headings. Set multiline headings with single
  spacing and omit end punctuation and word breaks at the line margin.
- Keep one continuous sequence for table numbers and another for figures.
  Insert each small table after its first reference. Put the caption above
  it, flush left, and follow the table with interpretation. Credit borrowed
  tables in a footnote.
- For a table split across pages, put the caption over the first part and
  leave off the bottom rule where the page breaks. Put figure captions
  centered below the image. Move any full-page or larger table or figure
  to an appendix.
- Put direct quotations in quotation marks. Number footnotes continuously
  and set them in justified 12 pt Times New Roman with single spacing.
  Alphabetize sources within the groups required by the guide.
- Work to the supervisor's schedule. Submit the review copy first, then
  the printed and signed final report for the public defense.

## Defense rehearsal

| Time | Part | What to show |
| --- | --- | --- |
| 0:00–0:45 | Problem and objective | Point out the status, owner, and deadline information on a single board |
| 0:45–2:00 | State model and ordering | Walk through permitted transitions and explain how tied deadlines are ordered |
| 2:00–3:15 | Object-oriented design | Use the class diagram to explain how the task and bug versions of `urgency_bonus()` differ |
| 3:15–5:45 | Working demonstration | Follow the README walkthrough using `--data build/demo.db` on each command. Run `task move 2 done` while item 2 is in `todo` and show the rejection. Complete item 1 with `task move 1 done`, then repeat the dated summary and show the overdue count go from 1 to 0 |
| 5:45–7:00 | Results and scope | Show test results, explain the snapshot lock and commit, and discuss the system's scope |

Use the timings to rehearse a presentation within the required 6–8 minutes.
Be ready to explain a queue decision, a rejected transition, and a committed
snapshot using the demonstration.
