#pragma once

#include <array>
#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace team_board {

/// Positive ID from the sequence for either members or work items.
using Id = int;
/// Calendar day in the Gregorian calendar, used to store deadlines and calculate totals.
using Date = std::chrono::sys_days;

/// Workflow stage of a task or bug.
enum class Status { todo, in_progress, done };
/// Base weight used when calculating a work item's urgency.
enum class Priority { low = 1, medium, high };
/// Defect impact added to a bug's base priority.
enum class Severity { minor = 1, major, critical };

[[nodiscard]] Id parse_id(std::string_view value);
[[nodiscard]] Date parse_date(std::string_view value);
[[nodiscard]] std::optional<Date> parse_due(std::string_view value);
[[nodiscard]] Status parse_status(std::string_view value);
[[nodiscard]] Priority parse_priority(std::string_view value);
[[nodiscard]] Severity parse_severity(std::string_view value);
[[nodiscard]] std::string format_date(Date date);
[[nodiscard]] std::string_view name(Status status);
[[nodiscard]] std::string_view name(Priority priority);
[[nodiscard]] std::string_view name(Severity severity);

/// Person registered on the board and available for assignment.
struct Member {
    Id id;
    std::string name;
};

/// Assigned counts by status for one member, including completed items.
using Workload = std::array<std::size_t, 3>;

/// Fields that can be changed on either kind of work item.
struct Details {
    std::string title;
    std::string description;
    Priority priority = Priority::medium;
    std::optional<Date> due;

    friend bool operator==(const Details&, const Details&) = default;
};

/// Base class that manages the fields, assignee, and state common to tasks and bugs.
class WorkItem {
public:
    virtual ~WorkItem() = default;

    [[nodiscard]] Id id() const noexcept { return id_; }
    [[nodiscard]] Status status() const noexcept { return status_; }
    /// Return whether this item can enter the target state directly.
    [[nodiscard]] bool can_move_to(Status target) const noexcept;
    [[nodiscard]] std::optional<Id> assignee() const noexcept { return assignee_; }
    [[nodiscard]] const Details& details() const noexcept { return details_; }
    /// An open item is overdue starting on the day after its deadline.
    [[nodiscard]] bool is_overdue(Date today) const noexcept;
    [[nodiscard]] virtual std::string_view kind() const noexcept = 0;
    /// Add the type-specific bonus to the item's priority.
    [[nodiscard]] int urgency() const noexcept;
    /// Report severity for item types that have one.
    [[nodiscard]] virtual std::optional<Severity> severity() const noexcept;

protected:
    WorkItem(Id id, Details details, Status status, std::optional<Id> assignee);
    WorkItem(const WorkItem&) = default;
    WorkItem& operator=(const WorkItem&) = delete;

private:
    friend class TeamBoard;

    [[nodiscard]] virtual std::unique_ptr<WorkItem> clone() const = 0;
    [[nodiscard]] virtual int urgency_bonus() const noexcept = 0;
    void edit(Details details);
    void move_to(Status target);

    Id id_;
    Details details_;
    Status status_;
    std::optional<Id> assignee_;
};

/// Work item that uses its priority as its full urgency score.
class Task final : public WorkItem {
public:
    Task(Id id, Details details, Status status = Status::todo,
         std::optional<Id> assignee = std::nullopt);

    [[nodiscard]] std::string_view kind() const noexcept override { return "task"; }

private:
    [[nodiscard]] std::unique_ptr<WorkItem> clone() const override;
    [[nodiscard]] int urgency_bonus() const noexcept override { return 0; }
};

/// Work item for a defect, ranked using priority and severity.
class Bug final : public WorkItem {
public:
    Bug(Id id, Details details, Severity severity, Status status = Status::todo,
        std::optional<Id> assignee = std::nullopt);

    [[nodiscard]] std::string_view kind() const noexcept override { return "bug"; }
    [[nodiscard]] std::optional<Severity> severity() const noexcept override { return severity_; }

private:
    [[nodiscard]] std::unique_ptr<WorkItem> clone() const override;
    [[nodiscard]] int urgency_bonus() const noexcept override;

    Severity severity_;
};

/// Assignment choices for selecting a subset of work.
enum class Assignment { any, unassigned, member };

/// Criteria used together to filter the board by status and assignment.
struct Filter {
    std::optional<Status> status;
    Assignment assignment = Assignment::any;
    Id member = 0;
};

/// Board totals calculated for the supplied reporting day.
struct Summary {
    std::size_t todo = 0;
    std::size_t in_progress = 0;
    std::size_t done = 0;
    std::size_t overdue = 0;
    std::size_t unassigned_open = 0;
};

/// Stores a board's members and items and applies its business rules.
class TeamBoard {
public:
    TeamBoard() = default;
    TeamBoard(const TeamBoard&) = delete;
    TeamBoard& operator=(const TeamBoard&) = delete;
    TeamBoard(TeamBoard&&) = default;
    TeamBoard& operator=(TeamBoard&&) = default;
    /// Reconstruct a snapshot with its saved counters and check its assignments.
    TeamBoard(Id next_member, Id next_item, std::vector<Member> members,
              std::vector<std::unique_ptr<WorkItem>> items);

    /// Add a team member and return the new member ID.
    Id add_member(std::string member_name);
    /// Put a new task in the backlog and return its ID.
    Id add_task(Details details);
    /// Record a bug with the specified severity in the backlog and return its ID.
    Id add_bug(Details details, Severity severity);
    /// Copy an item's details and type into a new, unassigned backlog item.
    Id duplicate(Id item);
    /// Set an existing item's editable details.
    void edit(Id item, Details details);
    /// Set the owner to a registered member or remove the current assignment.
    void assign(Id item, std::optional<Id> member);
    /// Change an item's state according to the transition table.
    void move(Id item, Status target);
    /// Remove an item and keep its former ID out of the allocation sequence.
    void remove(Id item);

    [[nodiscard]] Id next_member() const noexcept { return next_member_; }
    [[nodiscard]] Id next_item() const noexcept { return next_item_; }
    [[nodiscard]] const std::map<Id, Member>& members() const noexcept { return members_; }
    /// Find the work item associated with the given ID.
    [[nodiscard]] const WorkItem& item(Id id) const;
    /// Return non-owning pointers to the matching items in their queue order.
    [[nodiscard]] std::vector<const WorkItem*> list(Filter filter = {}) const;
    /// Return workflow totals and the counts for overdue and unassigned open items.
    [[nodiscard]] Summary summary(Date today) const;
    /// Return every member's assigned counts in todo, in-progress, and done order.
    [[nodiscard]] std::map<Id, Workload> workload() const;

private:
    void require_member(Id id) const;
    [[nodiscard]] WorkItem& find_item(Id id) const;

    Id next_member_ = 1;
    Id next_item_ = 1;
    std::map<Id, Member> members_;
    std::map<Id, std::unique_ptr<WorkItem>> items_;
};

}  // namespace team_board
