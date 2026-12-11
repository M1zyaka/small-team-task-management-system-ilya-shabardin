#include "item_editor.hpp"
#include "ui_values.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <utility>

namespace team_board::desktop {

ItemEditor::ItemEditor(const std::map<Id, Member>& members, const WorkItem* item,
                       Date today, QWidget* parent)
    : QDialog(parent), original_status_(item ? std::optional{item->status()} : std::nullopt),
      type_(new QComboBox(this)), severity_(new QComboBox(this)),
      severity_label_(new QLabel(tr("Severity"), this)), heading_(new QLabel(this)),
      title_(new QLineEdit(this)), description_(new QLineEdit(this)),
      priority_(new QComboBox(this)), has_deadline_(new QCheckBox(tr("Set a date"), this)),
      deadline_(new QDateEdit(this)), assignee_(new QComboBox(this)),
      status_(new QComboBox(this)), error_(new QLabel(this)), save_(new QPushButton(this))
{
    setObjectName("itemEditor");
    setMinimumWidth(520);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(23, 19, 23, 18);
    layout->setSpacing(13);
    heading_->setObjectName("dialogHeading");
    layout->addWidget(heading_);
    if (item) {
        auto* id = new QLabel(tr("%1 #%2").arg(title_case(item->kind())).arg(item->id()), this);
        id->setObjectName("subtle");
        layout->addWidget(id);
    }

    auto* form = new QFormLayout;
    form->setHorizontalSpacing(18);
    form->setVerticalSpacing(9);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    layout->addLayout(form);

    type_->setObjectName("itemKind");
    type_->addItem(tr("Task"), false);
    type_->addItem(tr("Bug"), true);
    form->addRow(tr("Type"), type_);

    severity_->setObjectName("itemSeverity");
    for (const auto level : {Severity::minor, Severity::major, Severity::critical}) {
        severity_->addItem(title_case(name(level)), static_cast<int>(level));
    }
    severity_->setCurrentIndex(1);
    severity_label_->setBuddy(severity_);
    form->addRow(severity_label_, severity_);

    title_->setObjectName("itemTitle");
    title_->setMaxLength(120);
    form->addRow(tr("&Title"), title_);
    description_->setObjectName("itemDescription");
    description_->setMaxLength(2000);
    description_->setPlaceholderText(tr("Optional single-line description"));
    form->addRow(tr("&Description"), description_);

    priority_->setObjectName("itemPriority");
    for (const auto priority : {Priority::low, Priority::medium, Priority::high}) {
        priority_->addItem(title_case(name(priority)), static_cast<int>(priority));
    }
    priority_->setCurrentIndex(1);
    form->addRow(tr("&Priority"), priority_);

    has_deadline_->setObjectName("hasDeadline");
    deadline_->setObjectName("itemDeadline");
    deadline_->setDateRange(QDate(1, 1, 1), QDate(9999, 12, 31));
    deadline_->setDate(calendar_date(today));
    deadline_->setDisplayFormat("yyyy-MM-dd");
    deadline_->setCalendarPopup(true);
    deadline_->setEnabled(false);
    auto* deadline_row = new QHBoxLayout;
    deadline_row->addWidget(has_deadline_);
    deadline_row->addWidget(deadline_, 1);
    form->addRow(new QLabel(tr("Deadline")), deadline_row);
    connect(has_deadline_, &QCheckBox::toggled, deadline_, &QWidget::setEnabled);

    assignee_->setObjectName("itemAssignee");
    assignee_->addItem(tr("Unassigned"), 0);
    for (const auto& [id, member] : members) {
        assignee_->addItem(tr("%1 (#%2)").arg(text(member.name)).arg(id), id);
    }
    form->addRow(tr("&Assignee"), assignee_);

    status_->setObjectName("itemStatus");
    const auto initial_status = original_status_.value_or(Status::todo);
    status_->addItem(status_label(initial_status), static_cast<int>(initial_status));
    if (item) {
        for (const auto target : statuses) {
            if (item->can_move_to(target)) {
                status_->addItem(status_label(target), static_cast<int>(target));
            }
        }
        type_->setCurrentIndex(item->severity() ? 1 : 0);
        type_->setEnabled(false);
        severity_->setEnabled(false);
        if (const auto level = item->severity()) {
            severity_->setCurrentIndex(severity_->findData(static_cast<int>(*level)));
        }
        title_->setText(text(item->details().title));
        description_->setText(text(item->details().description));
        priority_->setCurrentIndex(priority_->findData(static_cast<int>(item->details().priority)));
        assignee_->setCurrentIndex(assignee_->findData(item->assignee().value_or(0)));
        if (const auto due = item->details().due) {
            deadline_->setDate(calendar_date(*due));
            has_deadline_->setChecked(true);
        }
    }
    status_->setEnabled(item != nullptr);
    form->addRow(tr("&Status"), status_);

    error_->setObjectName("editorError");
    error_->setWordWrap(true);
    error_->hide();
    layout->addWidget(error_);
    auto* actions = new QHBoxLayout;
    if (item) {
        auto* remove = new QPushButton(tr("Delete"), this);
        remove->setObjectName("deleteItem");
        remove->setProperty("tone", "danger");
        connect(remove, &QPushButton::clicked, this, &ItemEditor::delete_requested);
        actions->addWidget(remove);
        auto* duplicate = new QPushButton(tr("Duplicate"), this);
        duplicate->setObjectName("duplicateItem");
        duplicate->setToolTip(tr("Copy the saved item to Todo without an assignee"));
        connect(duplicate, &QPushButton::clicked, this, &ItemEditor::duplicate_requested);
        actions->addWidget(duplicate);
    }
    actions->addStretch();
    auto* cancel = new QPushButton(tr("Cancel"), this);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    actions->addWidget(cancel);
    save_->setObjectName("saveItem");
    save_->setProperty("tone", "primary");
    save_->setDefault(true);
    connect(save_, &QPushButton::clicked, this, &ItemEditor::save_requested);
    actions->addWidget(save_);
    layout->addLayout(actions);
    connect(type_, &QComboBox::currentIndexChanged, this, &ItemEditor::update_type);
    update_type();
    title_->setFocus();
}

ItemDraft ItemEditor::draft() const
{
    Details details{title_->text().trimmed().toUtf8().toStdString(),
                    description_->text().toUtf8().toStdString(),
                    static_cast<Priority>(priority_->currentData().toInt()),
                    std::nullopt};
    if (has_deadline_->isChecked()) {
        details.due = parse_date(deadline_->date().toString(Qt::ISODate).toStdString());
    }
    ItemDraft result{std::move(details), std::nullopt, std::nullopt, std::nullopt};
    if (const Id member = assignee_->currentData().toInt()) {
        result.assignee = member;
    }
    if (type_->currentData().toBool()) {
        result.severity = static_cast<Severity>(severity_->currentData().toInt());
    }
    const auto target = static_cast<Status>(status_->currentData().toInt());
    if (original_status_ && target != *original_status_) {
        result.move = target;
    }
    return result;
}

void ItemEditor::show_error(const QString& message)
{
    error_->setText(message);
    error_->setVisible(!message.isEmpty());
}

void ItemEditor::update_type()
{
    const bool bug = type_->currentData().toBool();
    severity_->setVisible(bug);
    severity_label_->setVisible(bug);
    const auto title = original_status_ ? (bug ? tr("Edit bug") : tr("Edit task"))
                                        : (bug ? tr("New bug") : tr("New task"));
    setWindowTitle(title);
    heading_->setText(title);
    save_->setText(original_status_ ? tr("Save changes") : (bug ? tr("Create bug") : tr("Create task")));
}

}  // namespace team_board::desktop
