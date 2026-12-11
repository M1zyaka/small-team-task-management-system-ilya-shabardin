#include "team_board/model.hpp"
#include "team_board/storage.hpp"

#include <gtest/gtest.h>

#include <array>
#include <filesystem>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace {

team_board::Details details(std::string title = "Prepare release",
                            team_board::Priority priority = team_board::Priority::medium,
                            std::optional<team_board::Date> due = std::nullopt)
{
    return {std::move(title), "Check the test report.", priority, due};
}

TEST(Calendar, ParsesAndFormatsSupportedDates)
{
    for (const auto date : {"2024-02-29", "0001-01-01", "9999-12-31"}) {
        EXPECT_EQ(team_board::format_date(team_board::parse_date(date)), date);
    }
    EXPECT_FALSE(team_board::parse_due("-"));
    for (const auto invalid : {"2025-02-29", "1900-02-29", "0000-12-31", "2025-4-30", "2025-04-31"}) {
        SCOPED_TRACE(invalid);
        EXPECT_THROW((void)team_board::parse_date(invalid), std::invalid_argument);
    }
}

TEST(Board, EnforcesTransitionTable)
{
    using team_board::Status;
    constexpr std::array cases{
        std::tuple{Status::todo, Status::todo, false},
        std::tuple{Status::todo, Status::in_progress, true},
        std::tuple{Status::todo, Status::done, false},
        std::tuple{Status::in_progress, Status::todo, true},
        std::tuple{Status::in_progress, Status::in_progress, false},
        std::tuple{Status::in_progress, Status::done, true},
        std::tuple{Status::done, Status::todo, true},
        std::tuple{Status::done, Status::in_progress, false},
        std::tuple{Status::done, Status::done, false},
    };
    for (const auto& [from, to, allowed] : cases) {
        SCOPED_TRACE(std::string(team_board::name(from)) + " -> " + std::string(team_board::name(to)));
        std::vector<std::unique_ptr<team_board::WorkItem>> items;
        items.push_back(std::make_unique<team_board::Task>(1, details(), from));
        team_board::TeamBoard board{1, 2, {}, std::move(items)};
        EXPECT_EQ(board.item(1).can_move_to(to), allowed);
        if (allowed) {
            ASSERT_NO_THROW(board.move(1, to));
            EXPECT_EQ(board.item(1).status(), to);
        } else {
            EXPECT_THROW(board.move(1, to), std::invalid_argument);
            EXPECT_EQ(board.item(1).status(), from);
        }
    }
}

TEST(Board, PreservesInvariantsAfterRejectedChanges)
{
    team_board::TeamBoard board;
    const auto member = board.add_member("Avery Chen");
    EXPECT_THROW(board.add_member(" "), std::invalid_argument);
    EXPECT_THROW(board.add_task(details("")), std::invalid_argument);
    const auto item = board.add_task(details());
    EXPECT_EQ(item, 1);
    board.assign(item, member);
    EXPECT_THROW(board.assign(item, 99), std::invalid_argument);
    EXPECT_EQ(board.item(item).assignee(), member);
    EXPECT_THROW(board.edit(item, details("bad\ntext")), std::invalid_argument);
    EXPECT_EQ(board.item(item).details().title, "Prepare release");
    board.assign(item, std::nullopt);
    EXPECT_FALSE(board.item(item).assignee());
    board.remove(item);
    EXPECT_THROW((void)board.item(item), std::invalid_argument);
    EXPECT_EQ(board.add_task(details()), 2);

    team_board::TeamBoard exhausted{1, std::numeric_limits<team_board::Id>::max(), {}, {}};
    EXPECT_THROW(exhausted.add_task(details()), std::overflow_error);
}

TEST(Board, OrdersAndFiltersTheQueue)
{
    using team_board::Priority;
    using team_board::Status;
    team_board::TeamBoard board;
    const auto day = team_board::parse_date("2026-12-02");
    const auto earlier = team_board::parse_date("2026-12-01");
    const auto member = board.add_member("Avery Chen");
    const auto high = board.add_task(details("High priority", Priority::high, day));
    const auto critical = board.add_bug(details("Critical bug", Priority::medium, day),
                                        team_board::Severity::critical);
    const auto sooner = board.add_task(details("Earlier deadline", Priority::low, earlier));
    const auto later_id = board.add_task(details("Same deadline", Priority::high, day));
    const auto undated = board.add_task(details("No deadline", Priority::high));
    const auto closed = board.add_task(details("Finished", Priority::high, earlier));
    board.assign(high, member);
    board.move(closed, Status::in_progress);
    board.move(closed, Status::done);

    const auto items = board.list();
    const std::array expected{sooner, critical, high, later_id, undated, closed};
    ASSERT_EQ(items.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(items[i]->id(), expected[i]) << "Queue position " << i;
    }
    const auto focused = board.list({Status::todo, team_board::Assignment::member, member});
    ASSERT_EQ(focused.size(), 1);
    EXPECT_EQ(focused.front()->id(), high);
    EXPECT_EQ(board.list({Status::todo, team_board::Assignment::unassigned}).size(), 4);
}

TEST(Board, ReportsOpenAndAssignedWork)
{
    using team_board::Priority;
    using team_board::Status;
    team_board::TeamBoard board;
    const auto day = team_board::parse_date("2026-12-02");
    const auto yesterday = day - std::chrono::days{1};
    const auto member = board.add_member("Avery Chen");
    const auto other = board.add_member("Morgan Lee");
    const auto overdue = board.add_task(details("Overdue", Priority::medium, yesterday));
    board.add_task(details("Due today", Priority::medium, day));
    const auto closed = board.add_task(details("Finished", Priority::medium, yesterday));
    board.add_task(details("No deadline"));
    board.assign(overdue, member);
    board.assign(closed, member);
    board.move(overdue, Status::in_progress);
    board.move(closed, Status::in_progress);
    board.move(closed, Status::done);

    const auto result = board.summary(day);
    EXPECT_EQ(result.todo, 2);
    EXPECT_EQ(result.in_progress, 1);
    EXPECT_EQ(result.done, 1);
    EXPECT_EQ(result.overdue, 1);
    EXPECT_EQ(result.unassigned_open, 2);

    const auto workload = board.workload();
    EXPECT_EQ(workload.at(member), (team_board::Workload{0, 1, 1}));
    EXPECT_EQ(workload.at(other), team_board::Workload{});
}

TEST(Board, DuplicatesEachConcreteTypeWithIndependentDetails)
{
    team_board::TeamBoard board;
    const auto member = board.add_member("Avery Chen");
    const auto task = board.add_task(details("Exercise migration"));
    const auto bug = board.add_bug(
        details("Export fails", team_board::Priority::high, team_board::parse_date("2026-12-01")),
        team_board::Severity::critical);
    board.assign(bug, member);
    board.move(bug, team_board::Status::in_progress);
    board.move(bug, team_board::Status::done);

    const auto next = board.next_item();
    EXPECT_THROW(board.duplicate(99), std::invalid_argument);
    EXPECT_EQ(board.next_item(), next);
    const auto bug_copy = board.duplicate(bug);
    const auto& copy = board.item(bug_copy);
    EXPECT_EQ(copy.id(), next);
    EXPECT_EQ(copy.kind(), "bug");
    EXPECT_EQ(copy.severity(), team_board::Severity::critical);
    EXPECT_EQ(copy.details(), board.item(bug).details());
    EXPECT_EQ(copy.status(), team_board::Status::todo);
    EXPECT_FALSE(copy.assignee());

    board.edit(bug_copy, details("Retest export"));
    EXPECT_EQ(board.item(bug).details().title, "Export fails");
    EXPECT_EQ(board.item(bug).assignee(), member);
    EXPECT_EQ(board.item(bug).status(), team_board::Status::done);

    const auto& task_copy = board.item(board.duplicate(task));
    EXPECT_EQ(task_copy.kind(), "task");
    EXPECT_FALSE(task_copy.severity());
    EXPECT_EQ(task_copy.details(), board.item(task).details());
}

class SnapshotTest : public testing::Test {
protected:
    void SetUp() override
    {
        const auto temporary = std::filesystem::temp_directory_path();
        std::random_device random;
        for (int attempt = 0; attempt < 16; ++attempt) {
            const auto candidate = temporary / ("team-board-test-" + std::to_string(random()));
            if (std::filesystem::create_directory(candidate)) {
                directory_ = candidate;
                break;
            }
        }
        ASSERT_FALSE(directory_.empty());
        path = directory_ / "storage-test.db";
    }

    void TearDown() override
    {
        if (!directory_.empty()) {
            std::error_code error;
            std::filesystem::remove(path, error);
            EXPECT_FALSE(error) << error.message();
            std::filesystem::remove(directory_, error);
            EXPECT_FALSE(error) << error.message();
        }
    }

    std::filesystem::path path;

private:
    std::filesystem::path directory_;
};

TEST_F(SnapshotTest, RoundTripsConcreteItemsAndCounters)
{
    {
        const team_board::BoardFile first{path};
        team_board::TeamBoard board;
        const auto member = board.add_member("Avery Chen");
        const auto bug = board.add_bug(details(R"(Reproduce "missing\file")"), team_board::Severity::critical);
        const auto task = board.add_task(details());
        const auto removed = board.add_task(details());
        board.remove(removed);
        board.assign(bug, member);
        board.move(task, team_board::Status::in_progress);
        first.save(board);
    }
    const team_board::BoardFile second{path};
    const auto restored = second.load();
    EXPECT_EQ(restored.next_item(), 4);
    EXPECT_EQ(restored.item(1).details().title, R"(Reproduce "missing\file")");
    EXPECT_EQ(restored.item(1).kind(), "bug");
    EXPECT_EQ(restored.item(1).severity(), team_board::Severity::critical);
    EXPECT_EQ(restored.item(1).assignee(), 1);
    EXPECT_EQ(restored.item(2).kind(), "task");
    EXPECT_EQ(restored.item(2).status(), team_board::Status::in_progress);
}

TEST_F(SnapshotTest, ReleasesExclusiveLockAtScopeExit)
{
    {
        const team_board::BoardFile first{path};
        EXPECT_THROW((void)team_board::BoardFile{path}, std::runtime_error);
    }
    EXPECT_NO_THROW((void)team_board::BoardFile{path});
}

TEST(SnapshotStream, RejectsInvalidInputBeforeReplacingTheBoard)
{
    team_board::TeamBoard board;
    board.add_task(details("Existing"));
    std::istringstream invalid{"TEAM_BOARD 1 1 1\nEND trailing\n"};
    EXPECT_THROW(static_cast<void>(invalid >> board), std::invalid_argument);
    EXPECT_EQ(board.item(1).details().title, "Existing");

    std::stringstream snapshot;
    snapshot << board;
    team_board::TeamBoard restored;
    ASSERT_TRUE(snapshot >> restored);
    EXPECT_EQ(restored.item(1).details(), board.item(1).details());
}

}  // namespace
