#pragma once

#include "team_board/model.hpp"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;

namespace team_board::desktop {

/// Task or bug form data collected before a board update.
struct ItemDraft {
    Details details;
    std::optional<Id> assignee;
    std::optional<Status> move;
    std::optional<Severity> severity;
};

/// Shared dialog for new work items and updates to existing ones.
class ItemEditor final : public QDialog {
    Q_OBJECT

public:
    /// Populate fields for the supplied item, if any, and offer the current team members.
    explicit ItemEditor(const std::map<Id, Member>& members, const WorkItem* item,
                        Date today, QWidget* parent = nullptr);

    /// Collect the current input before the window applies it to the board.
    [[nodiscard]] ItemDraft draft() const;

    /// Display a failed validation or write and retain the entered values.
    void show_error(const QString& message);

signals:
    /// Signal that the user chose to save the form.
    void save_requested();
    /// Signal a request to delete the item being edited.
    void delete_requested();
    /// Signal a request to copy the saved item to the backlog.
    void duplicate_requested();

private:
    void update_type();

    std::optional<Status> original_status_;
    QComboBox* type_;
    QComboBox* severity_;
    QLabel* severity_label_;
    QLabel* heading_;
    QLineEdit* title_;
    QLineEdit* description_;
    QComboBox* priority_;
    QCheckBox* has_deadline_;
    QDateEdit* deadline_;
    QComboBox* assignee_;
    QComboBox* status_;
    QLabel* error_;
    QPushButton* save_;
};

}  // namespace team_board::desktop
