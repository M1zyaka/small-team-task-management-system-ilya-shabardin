#include "board_window.hpp"
#include "item_editor.hpp"
#include "ui_values.hpp"

#include "team_board/storage.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDragEnterEvent>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

#include <stdexcept>

namespace {

const team_board::Date reporting_date = team_board::parse_date("2026-09-10");

template<class Widget>
Widget* widget(const QObject& parent, const char* name)
{
    auto* child = parent.findChild<Widget*>(name);
    if (!child) {
        qFatal("Missing widget: %s", name);
    }
    return child;
}

template<class Dialog>
Dialog* active_dialog(const QWidget& parent)
{
    for (auto* child : parent.findChildren<Dialog*>()) {
        if (child->isVisible()) {
            return child;
        }
    }
    throw std::runtime_error("No visible dialog of the expected type was found.");
}

void click(const QObject& parent, const char* name)
{
    QTest::mouseClick(widget<QPushButton>(parent, name), Qt::LeftButton);
}

void choose(const QObject& parent, const char* name, const QVariant& value)
{
    auto* box = widget<QComboBox>(parent, name);
    const int index = box->findData(value);
    QVERIFY(index >= 0);
    box->setCurrentIndex(index);
}

team_board::desktop::ItemEditor* new_item(team_board::desktop::BoardWindow& window, const QString& title)
{
    click(window, "newItem");
    auto* editor = active_dialog<team_board::desktop::ItemEditor>(window);
    widget<QLineEdit>(*editor, "itemTitle")->setText(title);
    return editor;
}

team_board::desktop::ItemEditor* edit_first(team_board::desktop::BoardWindow& window)
{
    click(window, "listView");
    auto* table = widget<QTableWidget>(window, "itemTable");
    if (table->rowCount() == 0) {
        qFatal("The test expected a row to open in the item table.");
    }
    const auto position = table->visualItemRect(table->item(0, 1)).center();
    QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, position);
    QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, position);
    return active_dialog<team_board::desktop::ItemEditor>(window);
}

void seed_item(const std::filesystem::path& path)
{
    team_board::BoardFile file(path);
    auto board = file.load();
    board.add_task({"Existing task", "Created by the shared model", team_board::Priority::medium, {}});
    file.save(board);
}

}  // namespace

class DesktopTests final : public QObject {
    Q_OBJECT

private slots:
    void taskWorkflow()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = team_board::desktop::file_path(directory.filePath("board file.db"));
        team_board::desktop::BoardWindow window(path, reporting_date);
        window.show();

        click(window, "teamView");
        click(window, "newMember");
        auto* member = active_dialog<QInputDialog>(window);
        member->setTextValue("Mira");
        QTest::keyClick(member->findChild<QLineEdit*>(), Qt::Key_Return);
        QCOMPARE(widget<QTableWidget>(window, "teamTable")->rowCount(), 1);
        click(window, "boardView");

        auto* editor = new_item(window, "Plan release");
        choose(*editor, "itemAssignee", 1);
        choose(*editor, "itemPriority", static_cast<int>(team_board::Priority::high));
        widget<QCheckBox>(*editor, "hasDeadline")->setChecked(true);
        widget<QDateEdit>(*editor, "itemDeadline")->setDate(QDate(2026, 9, 9));
        click(*editor, "saveItem");
        QCOMPARE(widget<QListWidget>(window, "toDoLane")->count(), 1);
        QCOMPARE(widget<QLabel>(window, "overdueCount")->text(), QString("1"));
        {
            const auto board = team_board::BoardFile(path).load();
            const auto& item = board.item(1);
            QVERIFY(item.assignee() == 1);
            QVERIFY(item.details().due == team_board::parse_date("2026-09-09"));
            QCOMPARE(item.details().priority, team_board::Priority::high);
        }

        editor = edit_first(window);
        widget<QLineEdit>(*editor, "itemTitle")->setText("Review release");
        choose(*editor, "itemStatus", static_cast<int>(team_board::Status::in_progress));
        click(*editor, "saveItem");
        QCOMPARE(widget<QListWidget>(window, "progressLane")->count(), 1);

        editor = edit_first(window);
        choose(*editor, "itemStatus", static_cast<int>(team_board::Status::done));
        click(*editor, "saveItem");
        QCOMPARE(widget<QListWidget>(window, "doneLane")->count(), 1);
        QCOMPARE(widget<QLabel>(window, "overdueCount")->text(), QString("0"));

        editor = edit_first(window);
        choose(*editor, "itemStatus", static_cast<int>(team_board::Status::todo));
        click(*editor, "saveItem");
        {
            const auto board = team_board::BoardFile(path).load();
            QCOMPARE(board.item(1).status(), team_board::Status::todo);
            QCOMPARE(team_board::desktop::text(board.item(1).details().title), QString("Review release"));
        }

        editor = edit_first(window);
        click(*editor, "deleteItem");
        auto* confirm = active_dialog<QMessageBox>(*editor);
        QTest::mouseClick(confirm->button(QMessageBox::Cancel), Qt::LeftButton);
        QVERIFY(editor->isVisible());
        QCOMPARE(team_board::BoardFile(path).load().list().size(), std::size_t{1});

        click(*editor, "deleteItem");
        confirm = active_dialog<QMessageBox>(*editor);
        QTest::mouseClick(confirm->button(QMessageBox::Yes), Qt::LeftButton);
        QVERIFY(team_board::BoardFile(path).load().list().empty());
        QCOMPARE(widget<QTableWidget>(window, "itemTable")->rowCount(), 0);
    }

    void bugAndFilters()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = team_board::desktop::file_path(directory.filePath("board.db"));
        seed_item(path);
        team_board::desktop::BoardWindow window(path, reporting_date);
        window.show();

        auto* editor = new_item(window, "Login failure");
        choose(*editor, "itemKind", true);
        choose(*editor, "itemSeverity", static_cast<int>(team_board::Severity::critical));
        choose(*editor, "itemPriority", static_cast<int>(team_board::Priority::high));
        widget<QLineEdit>(*editor, "itemDescription")->setText("Occurs after a timeout.");
        QVERIFY(widget<QComboBox>(*editor, "itemSeverity")->isVisible());
        click(*editor, "saveItem");
        QCOMPARE(widget<QListWidget>(window, "toDoLane")->count(), 2);

        auto* search = widget<QLineEdit>(window, "searchItems");
        search->setText("TIMEOUT");
        auto* list = widget<QTableWidget>(window, "itemTable");
        QCOMPARE(list->rowCount(), 1);
        QCOMPARE(list->item(0, 2)->text(), QString("Bug"));

        search->clear();
        choose(window, "priorityFilter", static_cast<int>(team_board::Priority::high));
        choose(window, "assigneeFilter", 0);
        QCOMPARE(list->rowCount(), 1);
        choose(window, "statusFilter", static_cast<int>(team_board::Status::done));
        QCOMPARE(list->rowCount(), 0);
        const auto board = team_board::BoardFile(path).load();
        QVERIFY(board.item(2).severity() == team_board::Severity::critical);
    }

    void rejectedEdit()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = team_board::desktop::file_path(directory.filePath("board.db"));
        seed_item(path);
        team_board::desktop::BoardWindow window(path, reporting_date);
        window.show();

        auto* editor = new_item(window, "   ");
        click(*editor, "saveItem");
        QVERIFY(widget<QLabel>(*editor, "editorError")->isVisible());
        QCOMPARE(team_board::BoardFile(path).load().list().size(), std::size_t{1});
        editor->reject();

        editor = edit_first(window);
        auto* status = widget<QComboBox>(*editor, "itemStatus");
        QCOMPARE(status->findData(static_cast<int>(team_board::Status::done)), -1);
        {
            team_board::BoardFile file(path);
            auto board = file.load();
            board.edit(1, {"External edit", "", team_board::Priority::low, {}});
            file.save(board);
        }
        widget<QLineEdit>(*editor, "itemTitle")->setText("Stale edit");
        click(*editor, "saveItem");
        QVERIFY(widget<QLabel>(*editor, "editorError")->text().contains("changed"));
        click(*editor, "duplicateItem");
        const auto board = team_board::BoardFile(path).load();
        QCOMPARE(board.list().size(), std::size_t{1});
        QCOMPARE(team_board::desktop::text(board.item(1).details().title), QString("External edit"));
    }

    void duplicateSavedItem()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = team_board::desktop::file_path(directory.filePath("board.db"));
        {
            const team_board::BoardFile file(path);
            auto board = file.load();
            const auto member = board.add_member("Avery Chen");
            const auto id = board.add_bug({"Export fails", "After timeout", team_board::Priority::high, {}},
                                          team_board::Severity::critical);
            board.assign(id, member);
            board.move(id, team_board::Status::in_progress);
            file.save(board);
        }
        team_board::desktop::BoardWindow window(path, reporting_date);
        window.show();
        auto* editor = edit_first(window);
        widget<QLineEdit>(*editor, "itemTitle")->setText("Unsaved change");
        click(*editor, "duplicateItem");
        QVERIFY(editor->isVisible());
        QCOMPARE(widget<QLineEdit>(*editor, "itemTitle")->text(), QString("Unsaved change"));
        QCOMPARE(widget<QListWidget>(window, "toDoLane")->count(), 1);
        const auto restored = team_board::BoardFile(path).load();
        QVERIFY(restored.item(2).details() == restored.item(1).details());
        QVERIFY(restored.item(2).severity() == team_board::Severity::critical);
        QVERIFY(!restored.item(2).assignee());
        QCOMPARE(restored.item(2).status(), team_board::Status::todo);
        QCOMPARE(restored.item(1).status(), team_board::Status::in_progress);
    }

    void dragTransitions()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = team_board::desktop::file_path(directory.filePath("board.db"));
        seed_item(path);
        team_board::desktop::BoardWindow window(path, reporting_date);
        window.show();

        QMimeData mime;
        mime.setData("application/x-team-board-id", "1");
        const auto drop_in = [&window, &mime](const char* name) {
            auto* target = widget<QListWidget>(window, name)->viewport();
            QDragEnterEvent enter(QPoint(10, 10), Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(target, &enter);
            QDropEvent drop(QPointF(10, 10), Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(target, &drop);
            return drop.isAccepted();
        };
        QVERIFY(!drop_in("doneLane"));
        QCOMPARE(team_board::BoardFile(path).load().item(1).status(), team_board::Status::todo);
        QVERIFY(drop_in("progressLane"));
        QCOMPARE(team_board::BoardFile(path).load().item(1).status(), team_board::Status::in_progress);
        QVERIFY(drop_in("doneLane"));
        QCOMPARE(team_board::BoardFile(path).load().item(1).status(), team_board::Status::done);
    }


    void sharedSnapshot()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = team_board::desktop::file_path(directory.filePath("board.db"));
        seed_item(path);
        team_board::desktop::BoardWindow window(path, reporting_date);
        window.show();

        auto* editor = edit_first(window);
        QCOMPARE(widget<QLineEdit>(*editor, "itemTitle")->text(), QString("Existing task"));
        widget<QLineEdit>(*editor, "itemTitle")->setText("Changed in Qt");
        click(*editor, "saveItem");
        {
            team_board::BoardFile file(path);
            auto board = file.load();
            QCOMPARE(team_board::desktop::text(board.item(1).details().title), QString("Changed in Qt"));
            board.add_task({"Added outside Qt", "", team_board::Priority::low, {}});
            file.save(board);
        }
        click(window, "refreshBoard");
        QCOMPARE(widget<QTableWidget>(window, "itemTable")->rowCount(), 2);
    }
};

QTEST_MAIN(DesktopTests)
#include "qt_tests.moc"
