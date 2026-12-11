#pragma once

#include "team_board/model.hpp"

#include <QDate>
#include <QString>

#include <array>
#include <filesystem>

namespace team_board::desktop {

// The board columns use the workflow's original state order.
inline constexpr std::array statuses{Status::todo, Status::in_progress, Status::done};

inline QString text(std::string_view value)
{
    return QString::fromUtf8(value.data(), static_cast<qsizetype>(value.size()));
}

inline QString title_case(std::string_view value)
{
    auto label = text(value);
    if (!label.isEmpty()) {
        label[0] = label[0].toUpper();
    }
    return label;
}

inline QString status_label(Status status)
{
    switch (status) {
    case Status::todo:
        return QStringLiteral("To do");
    case Status::in_progress:
        return QStringLiteral("In progress");
    case Status::done:
        return QStringLiteral("Done");
    }
    return {};
}

inline QDate calendar_date(Date value)
{
    const std::chrono::year_month_day date{value};
    return QDate{int(date.year()), int(unsigned(date.month())), int(unsigned(date.day()))};
}

inline std::filesystem::path file_path(const QString& path)
{
    // Convert through UTF-16 so a snapshot path can contain Unicode characters.
    return std::filesystem::path{path.toStdU16String()};
}

}  // namespace team_board::desktop
