#include "board_window.hpp"
#include "ui_values.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QMessageBox>

#include <exception>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("Team Board");
    app.setApplicationVersion("1.1.0");
    app.setStyle("Fusion");

    QCommandLineParser parser;
    parser.setApplicationDescription("Track team tasks and bugs in a desktop window");
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption data("data", "Read and save the board at this file path.", "file", "team-board.db");
    const QCommandLineOption reporting_date("today", "Calculate the board totals for the supplied date.", "YYYY-MM-DD");
    parser.addOptions({data, reporting_date});
    parser.process(app);

    try {
        std::optional<team_board::Date> today;
        if (parser.isSet(reporting_date)) {
            today = team_board::parse_date(parser.value(reporting_date).toStdString());
        }
        team_board::desktop::BoardWindow window(team_board::desktop::file_path(parser.value(data)), today);
        window.show();
        return app.exec();
    } catch (const std::exception& error) {
        QMessageBox::critical(nullptr, "Team Board", QString::fromUtf8(error.what()));
        return 2;
    }
}
