#include "board_window.hpp"
#include "item_editor.hpp"
#include "ui_values.hpp"

#include "team_board/storage.hpp"

#include <QComboBox>
#include <QDrag>
#include <QDragEnterEvent>
#include <QFrame>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableWidget>
#include <QVBoxLayout>

#include <functional>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace team_board::desktop {
namespace {

constexpr auto item_mime = "application/x-team-board-id";

constexpr auto styles = R"(
QWidget { color: #172945; font-size: 13px; }
QMainWindow, QStackedWidget#pages, QWidget#boardPage, QWidget#teamPage, QDialog {
    background: #f5f7fb;
}
QFrame#rail { background: #182841; }
QLabel#brand { color: white; font-size: 21px; font-weight: 700; }
QLabel#railCaption { color: #a9bbd4; }
QPushButton[nav="true"] { text-align: left; color: #cfdbed; border: 0; background: transparent; }
QPushButton[nav="true"]:checked, QPushButton[nav="true"]:hover { background: #2a4264; color: white; }
QLabel#heading { font-size: 31px; font-weight: 700; }
QLabel#dialogHeading { font-size: 24px; font-weight: 700; }
QLabel#subtle { color: #50637e; }
QLabel#notice, QLabel#editorError { color: #942b39; padding: 5px 0; }
QFrame#metric, QFrame#card { background: white; border: 1px solid #dfe6f0; border-radius: 9px; }
QLabel#metricValue { font-size: 25px; font-weight: 700; }
QLabel#metricValue[overdue="true"] { color: #ad3646; }
QFrame#lane { border: 1px solid #dce5f1; border-radius: 9px; }
QFrame#lane[stage="0"] { background: #eaf0f8; }
QFrame#lane[stage="1"] { background: #e6effc; }
QFrame#lane[stage="2"] { background: #e3f2ed; }
QLabel#laneTitle, QLabel#cardTitle { font-weight: 700; }
QLabel#laneCount, QLabel#cardDetail { color: #475f80; }
QLabel#cardDeadline[late="true"] { color: #a22d3f; }
QListWidget { background: transparent; border: none; outline: 0; }
QListWidget::item:selected { background: transparent; }
QListWidget::item:focus { border: 1px solid #345fbc; border-radius: 9px; }
QTableWidget { background: white; alternate-background-color: #f3f6fb; border: 1px solid #dfe6f0; }
QHeaderView::section { background: #eaf0f8; border: 0; padding: 9px; font-weight: 600; }
QPushButton, QComboBox, QLineEdit, QDateEdit {
    background: white; border: 1px solid #cad6e7; border-radius: 6px; padding: 7px 10px;
}
QPushButton:hover, QComboBox:hover { border-color: #6a8ad3; background: #f1f5ff; }
QPushButton:focus, QComboBox:focus, QLineEdit:focus, QDateEdit:focus { border-color: #345fbc; }
QPushButton:checked { background: #e5eeff; border-color: #88a7e8; }
QPushButton[tone="primary"] { background: #2857bd; color: white; border-color: #2857bd; font-weight: 700; }
QPushButton[tone="primary"]:hover { background: #1d459e; }
QPushButton[tone="primary"]:disabled { background: #d7dfef; color: #50637e; border-color: #d7dfef; }
QPushButton[tone="danger"] { color: #a22d3f; }
)";

QLabel* label(const QString& value, const char* object_name)
{
    auto* widget = new QLabel(value);
    widget->setObjectName(object_name);
    widget->setTextFormat(Qt::PlainText);
    return widget;
}

QPushButton* button(const QString& value, const char* object_name)
{
    auto* widget = new QPushButton(value);
    widget->setObjectName(object_name);
    return widget;
}

QTableWidget* table(const QStringList& headings, const char* object_name, int stretch_column)
{
    auto* widget = new QTableWidget(0, static_cast<int>(headings.size()));
    widget->setObjectName(object_name);
    widget->setHorizontalHeaderLabels(headings);
    widget->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    widget->horizontalHeader()->setSectionResizeMode(stretch_column, QHeaderView::Stretch);
    widget->verticalHeader()->hide();
    widget->setSelectionBehavior(QAbstractItemView::SelectRows);
    widget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    widget->setAlternatingRowColors(true);
    widget->setShowGrid(false);
    widget->setWordWrap(false);
    return widget;
}

void add_row(QTableWidget* widget, const QStringList& cells, Id id)
{
    const int row = widget->rowCount();
    widget->insertRow(row);
    for (int column = 0; column < cells.size(); ++column) {
        auto* cell = new QTableWidgetItem(cells.at(column));
        cell->setData(Qt::UserRole, id);
        widget->setItem(row, column, cell);
    }
}

auto editable_state(const WorkItem& item)
{
    return std::tuple{item.details(), item.assignee(), item.status()};
}

class LaneList final : public QListWidget {
public:
    using Drop = std::function<bool(Id)>;

    explicit LaneList(Drop drop) : drop_(std::move(drop))
    {
        setSelectionMode(SingleSelection);
        setDragDropMode(DragDrop);
        setDefaultDropAction(Qt::MoveAction);
        setSpacing(4);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }

protected:
    void startDrag(Qt::DropActions) override
    {
        auto* item = currentItem();
        if (!item) {
            return;
        }
        auto* mime = new QMimeData;
        mime->setData(item_mime, QByteArray::number(item->data(Qt::UserRole).toInt()));
        QDrag drag(this);
        drag.setMimeData(mime);
        if (auto* card = itemWidget(item)) {
            drag.setPixmap(card->grab());
        }
        drag.exec(Qt::MoveAction);
    }

    void dragEnterEvent(QDragEnterEvent* event) override
    {
        if (event->source() != this && event->mimeData()->hasFormat(item_mime)) {
            event->acceptProposedAction();
        }
    }

    void dragMoveEvent(QDragMoveEvent* event) override
    {
        if (event->source() != this && event->mimeData()->hasFormat(item_mime)) {
            event->acceptProposedAction();
        }
    }

    void dropEvent(QDropEvent* event) override
    {
        bool valid_id = false;
        const Id id = event->mimeData()->data(item_mime).toInt(&valid_id);
        if (valid_id && event->source() != this && drop_(id)) {
            event->acceptProposedAction();
        }
    }

private:
    Drop drop_;
};

}  // namespace

BoardWindow::BoardWindow(std::filesystem::path path, std::optional<Date> today, QWidget* parent)
    : QMainWindow(parent), path_(std::move(path)), fixed_date_(today)
{
    setWindowTitle(tr("Team Board | Small Team Task Management"));
    setMinimumSize(980, 630);
    resize(1210, 770);
    setStyleSheet(styles);

    auto* central = new QWidget(this);
    auto* shell = new QHBoxLayout(central);
    shell->setContentsMargins(0, 0, 0, 0);
    shell->setSpacing(0);
    setCentralWidget(central);

    auto* rail = new QFrame;
    rail->setObjectName("rail");
    rail->setFixedWidth(178);
    auto* navigation = new QVBoxLayout(rail);
    navigation->setContentsMargins(14, 23, 14, 20);
    navigation->setSpacing(8);
    navigation->addWidget(label(tr("Team Board"), "brand"));
    navigation->addWidget(label(tr("Team workspace"), "railCaption"));
    navigation->addSpacing(24);
    board_view_ = button(tr("Board"), "boardView");
    team_view_ = button(tr("Team"), "teamView");
    for (auto* tab : {board_view_, team_view_}) {
        tab->setCheckable(true);
        tab->setProperty("nav", true);
        navigation->addWidget(tab);
    }
    navigation->addStretch();
    auto* refresh_button = button(tr("Refresh board"), "refreshBoard");
    refresh_button->setProperty("nav", true);
    navigation->addWidget(refresh_button);
    shell->addWidget(rail);

    auto* workspace = new QVBoxLayout;
    workspace->setContentsMargins(22, 18, 22, 13);
    workspace->setSpacing(7);
    shell->addLayout(workspace, 1);
    notice_ = label({}, "notice");
    notice_->setWordWrap(true);
    notice_->hide();
    workspace->addWidget(notice_);
    pages_ = new QStackedWidget;
    pages_->setObjectName("pages");
    workspace->addWidget(pages_, 1);

    auto* board_page = new QWidget;
    board_page->setObjectName("boardPage");
    auto* board_layout = new QVBoxLayout(board_page);
    board_layout->setContentsMargins(0, 0, 0, 0);
    board_layout->setSpacing(13);
    pages_->addWidget(board_page);
    auto* board_header = new QHBoxLayout;
    board_header->addWidget(label(tr("Board"), "heading"));
    board_header->addStretch();
    add_item_ = button(tr("+ New item"), "newItem");
    add_item_->setProperty("tone", "primary");
    board_header->addWidget(add_item_);
    board_layout->addLayout(board_header);

    auto* metric_row = new QHBoxLayout;
    const std::array metric_names{tr("To do"), tr("In progress"), tr("Done"), tr("Overdue")};
    for (std::size_t i = 0; i < metrics_.size(); ++i) {
        auto* metric = new QFrame;
        metric->setObjectName("metric");
        auto* column = new QVBoxLayout(metric);
        column->setContentsMargins(13, 9, 13, 8);
        column->setSpacing(3);
        column->addWidget(label(metric_names[i], "subtle"));
        metrics_[i] = label({}, "metricValue");
        metrics_[i]->setProperty("overdue", i == 3);
        if (i == 3) {
            metrics_[i]->setAccessibleName(tr("Overdue count"));
            metrics_[i]->setObjectName("overdueCount");
            metrics_[i]->setStyleSheet("font-size: 25px; font-weight: 700; color: #ad3646;");
        }
        column->addWidget(metrics_[i]);
        metric_row->addWidget(metric, 1);
    }
    board_layout->addLayout(metric_row);

    auto* filters = new QHBoxLayout;
    search_ = new QLineEdit;
    search_->setObjectName("searchItems");
    search_->setPlaceholderText(tr("Search titles, descriptions, or IDs"));
    search_->setAccessibleName(tr("Search items"));
    search_->setClearButtonEnabled(true);
    filters->addWidget(search_, 1);

    status_ = new QComboBox;
    status_->setObjectName("statusFilter");
    status_->setAccessibleName(tr("Filter by status"));
    status_->addItem(tr("All statuses"));
    for (const auto status : statuses) {
        status_->addItem(status_label(status), static_cast<int>(status));
    }
    filters->addWidget(status_);
    priority_ = new QComboBox;
    priority_->setObjectName("priorityFilter");
    priority_->setAccessibleName(tr("Filter by priority"));
    priority_->addItem(tr("All priorities"));
    for (const auto priority : {Priority::low, Priority::medium, Priority::high}) {
        priority_->addItem(title_case(name(priority)), static_cast<int>(priority));
    }
    filters->addWidget(priority_);
    assignee_ = new QComboBox;
    assignee_->setObjectName("assigneeFilter");
    assignee_->setAccessibleName(tr("Filter by assignee"));
    assignee_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    assignee_->setMinimumContentsLength(12);
    filters->addWidget(assignee_);
    board_layout->addLayout(filters);

    auto* view_row = new QHBoxLayout;
    result_count_ = label({}, "subtle");
    result_count_->setObjectName("resultCount");
    result_count_->setStyleSheet("color: #50637e;");
    view_row->addWidget(result_count_, 1);
    auto* kanban = button(tr("Columns"), "columnsView");
    auto* list = button(tr("List"), "listView");
    kanban->setCheckable(true);
    list->setCheckable(true);
    kanban->setChecked(true);
    view_row->addWidget(kanban);
    view_row->addWidget(list);
    board_layout->addLayout(view_row);

    views_ = new QStackedWidget;
    auto* columns = new QWidget;
    auto* lane_row = new QHBoxLayout(columns);
    lane_row->setContentsMargins(0, 0, 0, 0);
    lane_row->setSpacing(10);
    const auto enable_editor = [this](auto* view, auto double_clicked) {
        const auto open_item = [this](const auto* item) {
            if (item) {
                show_editor(item->data(Qt::UserRole).toInt());
            }
        };
        connect(view, double_clicked, this, open_item);
        for (const auto key : {Qt::Key_Return, Qt::Key_Enter}) {
            auto* shortcut = new QShortcut(QKeySequence(key), view);
            shortcut->setContext(Qt::WidgetWithChildrenShortcut);
            connect(shortcut, &QShortcut::activated, this, [view, open_item] {
                open_item(view->currentItem());
            });
        }
    };
    const std::array lane_names{"toDoLane", "progressLane", "doneLane"};
    for (std::size_t i = 0; i < statuses.size(); ++i) {
        auto* lane = new QFrame;
        lane->setObjectName("lane");
        lane->setProperty("stage", static_cast<int>(i));
        auto* lane_column = new QVBoxLayout(lane);
        lane_column->setContentsMargins(6, 8, 6, 4);
        auto* lane_heading = new QHBoxLayout;
        lane_heading->setContentsMargins(6, 0, 6, 0);
        lane_heading->addWidget(label(status_label(statuses[i]), "laneTitle"), 1);
        lane_counts_[i] = label({}, "laneCount");
        lane_heading->addWidget(lane_counts_[i]);
        lane_column->addLayout(lane_heading);
        auto* items = new LaneList([this, target = statuses[i]](Id id) {
            try {
                apply([=](TeamBoard& board) { board.move(id, target); });
                statusBar()->showMessage(tr("Status updated."), 4500);
                return true;
            } catch (const std::exception& error) {
                statusBar()->showMessage(QString::fromUtf8(error.what()), 7000);
                return false;
            }
        });
        items->setObjectName(lane_names[i]);
        items->setAccessibleName(status_label(statuses[i]));
        enable_editor(items, &QListWidget::itemDoubleClicked);
        lanes_[i] = items;
        lane_column->addWidget(items);
        lane_row->addWidget(lane, 1);
    }
    views_->addWidget(columns);
    item_table_ = table({tr("ID"), tr("Title"), tr("Type"), tr("Priority"), tr("Assignee"),
                         tr("Deadline"), tr("Status")}, "itemTable", 1);
    enable_editor(item_table_, &QTableWidget::itemDoubleClicked);
    views_->addWidget(item_table_);
    board_layout->addWidget(views_, 1);

    auto* team_page = new QWidget;
    team_page->setObjectName("teamPage");
    auto* team_layout = new QVBoxLayout(team_page);
    team_layout->setContentsMargins(0, 0, 0, 0);
    team_layout->setSpacing(13);
    auto* team_header = new QHBoxLayout;
    team_header->addWidget(label(tr("Team"), "heading"), 1);
    add_member_ = button(tr("+ Add member"), "newMember");
    add_member_->setProperty("tone", "primary");
    team_header->addWidget(add_member_);
    team_layout->addLayout(team_header);
    unassigned_ = label({}, "subtle");
    team_layout->addWidget(unassigned_);
    team_table_ = table({tr("ID"), tr("Member"), tr("To do"), tr("In progress"), tr("Done")},
                        "teamTable", 1);
    team_layout->addWidget(team_table_, 1);
    pages_->addWidget(team_page);

    statusBar()->setSizeGripEnabled(false);
    connect(board_view_, &QPushButton::clicked, this, [this] { select_team(false); });
    connect(team_view_, &QPushButton::clicked, this, [this] { select_team(true); });
    connect(add_item_, &QPushButton::clicked, this, [this] { show_editor(); });
    connect(add_member_, &QPushButton::clicked, this, &BoardWindow::show_add_member);
    connect(refresh_button, &QPushButton::clicked, this, &BoardWindow::refresh);
    connect(search_, &QLineEdit::textChanged, this, &BoardWindow::render_items);
    for (const auto combo : {status_, priority_, assignee_}) {
        connect(combo, &QComboBox::currentIndexChanged, this, &BoardWindow::render_items);
    }
    connect(kanban, &QPushButton::clicked, this, [=, this] {
        views_->setCurrentIndex(0);
        kanban->setChecked(true);
        list->setChecked(false);
    });
    connect(list, &QPushButton::clicked, this, [=, this] {
        views_->setCurrentIndex(1);
        kanban->setChecked(false);
        list->setChecked(true);
    });

    select_team(false);
    refresh();
}

Date BoardWindow::today() const
{
    return fixed_date_.value_or(std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now()));
}

QString BoardWindow::assignee_name(const WorkItem& item) const
{
    if (const auto assignee = item.assignee()) {
        return text(board_.members().at(*assignee).name);
    }
    return tr("Unassigned");
}

void BoardWindow::select_team(bool team)
{
    pages_->setCurrentIndex(team ? 1 : 0);
    team_view_->setChecked(team);
    board_view_->setChecked(!team);
    statusBar()->showMessage(team ? tr("Register a team member to make them available for assignments.")
                                  : tr("Double-click to edit an item. Drag a card to change its status."), 6500);
}

void BoardWindow::refresh()
{
    try {
        board_ = BoardFile(path_).load();
        loaded_ = true;
        notice_->hide();
    } catch (const std::exception& error) {
        loaded_ = false;
        notice_->setText(tr("Could not load the board. %1").arg(QString::fromUtf8(error.what())));
        notice_->show();
    }
    add_item_->setEnabled(loaded_);
    add_member_->setEnabled(loaded_);
    render();
}

void BoardWindow::render()
{
    const auto summary = board_.summary(today());
    const std::array counts{summary.todo, summary.in_progress, summary.done, summary.overdue};
    for (std::size_t i = 0; i < counts.size(); ++i) {
        metrics_[i]->setText(QString::number(counts[i]));
    }

    {
        const QSignalBlocker block(assignee_);
        const auto previous = assignee_->currentData();
        assignee_->clear();
        assignee_->addItem(tr("All assignees"));
        assignee_->addItem(tr("Unassigned"), 0);
        for (const auto& [id, member] : board_.members()) {
            assignee_->addItem(text(member.name), id);
        }
        assignee_->setCurrentIndex(qMax(0, assignee_->findData(previous)));
    }

    unassigned_->setText(tr("Unassigned open items: %1").arg(summary.unassigned_open));
    const auto workload = board_.workload();
    team_table_->setRowCount(0);
    for (const auto& [id, member] : board_.members()) {
        const auto& counts_for_member = workload.at(id);
        add_row(team_table_, {QString::number(id), text(member.name), QString::number(counts_for_member[0]),
                              QString::number(counts_for_member[1]), QString::number(counts_for_member[2])}, id);
    }
    render_items();
}

void BoardWindow::render_items()
{
    Filter filter;
    if (status_->currentIndex() > 0) {
        filter.status = static_cast<Status>(status_->currentData().toInt());
    }
    if (assignee_->currentIndex() > 0) {
        filter.member = assignee_->currentData().toInt();
        filter.assignment = filter.member ? Assignment::member : Assignment::unassigned;
    }
    for (auto* lane : lanes_) {
        lane->clear();
    }
    item_table_->setRowCount(0);

    const QString query = search_->text().trimmed();
    const auto date = today();
    for (const auto* item : board_.list(filter)) {
        const auto& details = item->details();
        if (priority_->currentIndex() > 0 && static_cast<int>(details.priority) != priority_->currentData().toInt()) {
            continue;
        }
        const auto id = QString::number(item->id());
        const auto title = text(details.title);
        const auto description = text(details.description);
        if (!query.isEmpty() && !title.contains(query, Qt::CaseInsensitive)
            && !description.contains(query, Qt::CaseInsensitive) && query != id && query != "#" + id) {
            continue;
        }
        const auto kind = title_case(item->kind());
        const auto priority = title_case(name(details.priority));
        const auto assignee = assignee_name(*item);
        const auto due = details.due ? calendar_date(*details.due).toString(Qt::ISODate) : QString{};
        const bool overdue = item->is_overdue(date);
        add_row(item_table_, {id, title, kind, priority, assignee, due, status_label(item->status())}, item->id());

        auto* entry = new QListWidgetItem(title, lanes_[static_cast<std::size_t>(item->status())]);
        entry->setData(Qt::UserRole, item->id());
        entry->setSizeHint(QSize(0, 89));
        entry->setToolTip(description.isEmpty() ? title : title + "\n" + description);

        auto* card = new QFrame;
        card->setObjectName("card");
        card->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto* heading = new QVBoxLayout(card);
        heading->setContentsMargins(9, 6, 9, 6);
        heading->setSpacing(2);
        const auto type_line = tr("#%1  |  %2  |  %3 priority").arg(id, kind, priority);
        heading->addWidget(label(type_line, "cardDetail"));
        auto* item_title = label(title, "cardTitle");
        item_title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        heading->addWidget(item_title);
        auto deadline = due.isEmpty() ? assignee : tr("%1  |  %2").arg(assignee, due);
        if (overdue) {
            deadline = tr("%1  |  Overdue").arg(deadline);
        }
        auto* item_deadline = label(deadline, "cardDeadline");
        item_deadline->setProperty("late", overdue);
        item_deadline->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        heading->addWidget(item_deadline);
        lanes_[static_cast<std::size_t>(item->status())]->setItemWidget(entry, card);
    }
    for (std::size_t i = 0; i < lanes_.size(); ++i) {
        lane_counts_[i]->setText(QString::number(lanes_[i]->count()));
    }
    result_count_->setText(tr("Items shown: %1").arg(item_table_->rowCount()));
}

void BoardWindow::apply(const std::function<void(TeamBoard&)>& change)
{
    TeamBoard latest;
    {
        BoardFile file(path_);
        latest = file.load();
        change(latest);
        file.save(latest);
    }
    board_ = std::move(latest);
    loaded_ = true;
    notice_->hide();
    render();
}

void BoardWindow::show_editor(std::optional<Id> id)
{
    if (!loaded_) {
        return;
    }
    const WorkItem* item = id ? &board_.item(*id) : nullptr;
    auto* editor = new ItemEditor(board_.members(), item, today(), this);
    editor->setAttribute(Qt::WA_DeleteOnClose);
    const auto original = item ? std::optional{editable_state(*item)} : std::nullopt;
    const auto require_current = [id, original](const TeamBoard& board) {
        if (id && editable_state(board.item(*id)) != *original) {
            throw std::runtime_error("This item changed after the editor opened. Close the editor and refresh the board.");
        }
    };
    connect(editor, &ItemEditor::save_requested, editor, [this, editor, id, require_current] {
        try {
            auto draft = editor->draft();
            apply([&](TeamBoard& board) {
                require_current(board);
                Id saved;
                if (id) {
                    saved = *id;
                    board.edit(saved, std::move(draft.details));
                } else if (draft.severity) {
                    saved = board.add_bug(std::move(draft.details), *draft.severity);
                } else {
                    saved = board.add_task(std::move(draft.details));
                }
                board.assign(saved, draft.assignee);
                if (draft.move) {
                    board.move(saved, *draft.move);
                }
            });
            editor->accept();
            statusBar()->showMessage(id ? tr("Changes saved.") : tr("Item created."), 4500);
        } catch (const std::exception& error) {
            editor->show_error(QString::fromUtf8(error.what()));
        }
    });
    if (id) {
        connect(editor, &ItemEditor::duplicate_requested, editor, [this, editor, id = *id, require_current] {
            try {
                Id copy = 0;
                apply([&](TeamBoard& board) {
                    require_current(board);
                    copy = board.duplicate(id);
                });
                statusBar()->showMessage(tr("Created copy #%1 in Todo.").arg(copy), 4500);
            } catch (const std::exception& error) {
                editor->show_error(QString::fromUtf8(error.what()));
            }
        });
        connect(editor, &ItemEditor::delete_requested, editor, [this, editor, id = *id, require_current] {
            auto* confirmation = new QMessageBox(QMessageBox::Question, tr("Delete item"),
                tr("Remove item #%1 from the board?").arg(id), QMessageBox::Yes | QMessageBox::Cancel, editor);
            confirmation->setObjectName("deleteConfirmation");
            confirmation->setDefaultButton(QMessageBox::Cancel);
            confirmation->setAttribute(Qt::WA_DeleteOnClose);
            connect(confirmation, &QMessageBox::finished, editor, [this, editor, id, require_current](int result) {
                if (result != QMessageBox::Yes) {
                    return;
                }
                try {
                    apply([&](TeamBoard& board) {
                        require_current(board);
                        board.remove(id);
                    });
                    editor->accept();
                    statusBar()->showMessage(tr("Item deleted."), 4500);
                } catch (const std::exception& error) {
                    editor->show_error(QString::fromUtf8(error.what()));
                }
            });
            confirmation->open();
        });
    }
    editor->open();
}

void BoardWindow::show_add_member()
{
    auto* dialog = new QInputDialog(this);
    dialog->setObjectName("memberDialog");
    dialog->setWindowTitle(tr("Add team member"));
    dialog->setLabelText(tr("Member name"));
    dialog->setOkButtonText(tr("Add member"));
    dialog->setInputMode(QInputDialog::TextInput);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QInputDialog::textValueSelected, this, [this](const QString& name) {
        try {
            apply([&](TeamBoard& board) { board.add_member(name.trimmed().toUtf8().toStdString()); });
            statusBar()->showMessage(tr("You can now assign work to this member."), 4500);
        } catch (const std::exception& error) {
            auto* message = new QMessageBox(QMessageBox::Warning, tr("Cannot add member"),
                QString::fromUtf8(error.what()), QMessageBox::Ok, this);
            message->setAttribute(Qt::WA_DeleteOnClose);
            message->open();
        }
    });
    dialog->open();
}

}  // namespace team_board::desktop
