#pragma once

#include "team_board/model.hpp"

#include <QMainWindow>

#include <array>
#include <filesystem>
#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTableWidget;

namespace team_board::desktop {

/// Desktop views for work items and team workload using the CLI's snapshot format.
class BoardWindow final : public QMainWindow {
    Q_OBJECT

public:
    /// Display the board at this path, with an optional fixed day for reports.
    explicit BoardWindow(std::filesystem::path path, std::optional<Date> today = std::nullopt,
                         QWidget* parent = nullptr);

private:
    [[nodiscard]] Date today() const;
    [[nodiscard]] QString assignee_name(const WorkItem& item) const;
    void refresh();
    void render();
    void render_items();
    void select_team(bool team);
    void show_editor(std::optional<Id> id = std::nullopt);
    void show_add_member();
    void apply(const std::function<void(TeamBoard&)>& change);

    std::filesystem::path path_;
    std::optional<Date> fixed_date_;
    TeamBoard board_;
    bool loaded_ = false;
    QStackedWidget* pages_;
    QStackedWidget* views_;
    QPushButton* board_view_;
    QPushButton* team_view_;
    QPushButton* add_item_;
    QPushButton* add_member_;
    QLineEdit* search_;
    QComboBox* status_;
    QComboBox* priority_;
    QComboBox* assignee_;
    QLabel* notice_;
    QLabel* result_count_;
    QLabel* unassigned_;
    std::array<QLabel*, 4> metrics_;
    std::array<QListWidget*, 3> lanes_;
    std::array<QLabel*, 3> lane_counts_;
    QTableWidget* item_table_;
    QTableWidget* team_table_;
};

}  // namespace team_board::desktop
