#include "team_board/storage.hpp"

#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace team_board {
namespace {

constexpr std::string_view snapshot_version = "1";

std::string display_path(const std::filesystem::path& path)
{
    const auto utf8 = path.u8string();
    return {utf8.begin(), utf8.end()};
}

std::string read_word(std::istream& record)
{
    std::string word;
    if (!(record >> word)) {
        throw std::invalid_argument("A field is missing.");
    }
    return word;
}

std::string read_text(std::istream& record)
{
    record >> std::ws;
    std::string value;
    if (record.peek() != '"' || !(record >> std::quoted(value))) {
        throw std::invalid_argument("Expected a quoted text field.");
    }
    return value;
}

void require_end(std::istream& record)
{
    if (record >> std::ws && record.peek() != std::char_traits<char>::eof()) {
        throw std::invalid_argument("Unexpected field after the record.");
    }
}

class ItemRecordReader {
public:
    virtual ~ItemRecordReader() = default;

    [[nodiscard]] std::unique_ptr<WorkItem> read(std::istream& record) const
    {
        const Id id = parse_id(read_word(record));
        const Status status = parse_status(read_word(record));
        const Priority priority = parse_priority(read_word(record));
        const auto due = parse_due(read_word(record));
        const auto assignee_field = read_word(record);
        const auto assignee = assignee_field == "-" ? std::nullopt
                                                   : std::optional{parse_id(assignee_field)};
        Details details{read_text(record), read_text(record), priority, due};
        return create(record, id, std::move(details), status, assignee);
    }

private:
    [[nodiscard]] virtual std::unique_ptr<WorkItem> create(std::istream& record, Id id,
        Details details, Status status, std::optional<Id> assignee) const = 0;
};

class TaskRecordReader final : public ItemRecordReader {
private:
    [[nodiscard]] std::unique_ptr<WorkItem> create(std::istream&, Id id, Details details,
        Status status, std::optional<Id> assignee) const override
    {
        return std::make_unique<Task>(id, std::move(details), status, assignee);
    }
};

class BugRecordReader final : public ItemRecordReader {
private:
    [[nodiscard]] std::unique_ptr<WorkItem> create(std::istream& record, Id id, Details details,
        Status status, std::optional<Id> assignee) const override
    {
        const auto severity = parse_severity(read_word(record));
        return std::make_unique<Bug>(id, std::move(details), severity, status, assignee);
    }
};

TeamBoard read_board(std::istream& input)
{
    std::string line;
    if (!std::getline(input, line)) {
        throw std::invalid_argument("Snapshot header is missing.");
    }
    std::istringstream header{line};
    if (read_word(header) != "TEAM_BOARD" || read_word(header) != snapshot_version) {
        throw std::invalid_argument("Unsupported snapshot format or version.");
    }
    const Id next_member = parse_id(read_word(header));
    const Id next_item = parse_id(read_word(header));
    require_end(header);

    std::vector<Member> members;
    std::vector<std::unique_ptr<WorkItem>> items;
    std::size_t line_number = 1;
    bool ended = false;
    while (std::getline(input, line)) {
        ++line_number;
        std::istringstream record{line};
        try {
            if (ended) {
                throw std::invalid_argument("Unexpected record after END.");
            }
            const std::string kind = read_word(record);
            if (kind == "MEMBER") {
                members.push_back({parse_id(read_word(record)), read_text(record)});
            } else if (kind == "TASK") {
                items.push_back(TaskRecordReader{}.read(record));
            } else if (kind == "BUG") {
                items.push_back(BugRecordReader{}.read(record));
            } else if (kind == "END") {
                ended = true;
            } else {
                throw std::invalid_argument("Unknown record type.");
            }
            require_end(record);
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument("Line " + std::to_string(line_number) + ": " + error.what());
        }
    }
    if (input.bad() || !input.eof()) {
        throw std::runtime_error("Could not read the complete snapshot.");
    }
    // The END marker catches truncation even after a complete record.
    if (!ended) {
        throw std::invalid_argument("Snapshot has no END record.");
    }
    return TeamBoard{next_member, next_item, std::move(members), std::move(items)};
}

}  // namespace

std::ostream& operator<<(std::ostream& output, const TeamBoard& board)
{
    output << "TEAM_BOARD " << snapshot_version << ' ' << board.next_member() << ' '
           << board.next_item() << '\n';
    for (const auto& [id, member] : board.members()) {
        output << "MEMBER " << id << ' ' << std::quoted(member.name) << '\n';
    }
    for (const auto* item : board.list()) {
        const auto& details = item->details();
        const auto assignee = item->assignee();
        const auto severity = item->severity();
        output << (severity ? "BUG" : "TASK") << ' ' << item->id() << ' ' << name(item->status())
               << ' ' << name(details.priority) << ' '
               << (details.due ? format_date(*details.due) : "-") << ' '
               << (assignee ? std::to_string(*assignee) : "-") << ' '
               << std::quoted(details.title) << ' ' << std::quoted(details.description);
        if (severity) {
            output << ' ' << name(*severity);
        }
        output << '\n';
    }
    return output << "END\n";
}

std::istream& operator>>(std::istream& input, TeamBoard& board)
{
    auto parsed = read_board(input);
    // The final getline checks that the snapshot has no records following END.
    input.clear(input.rdstate() & ~std::ios::failbit);
    board = std::move(parsed);
    return input;
}

BoardFile::BoardFile(std::filesystem::path path) : path_(std::move(path))
{
    if (path_.filename().empty() || path_.filename() == "." || path_.filename() == "..") {
        throw std::invalid_argument("The board path must name a file.");
    }
    lock_ = path_;
    lock_ += ".lock";
    staging_ = lock_ / "pending.db";
    // One directory-creation operation claims the lock.
    if (!std::filesystem::create_directory(lock_)) {
        throw std::runtime_error("Board is locked: " + display_path(lock_));
    }
}

BoardFile::~BoardFile() noexcept
{
    std::error_code ignored;
    std::filesystem::remove(staging_, ignored);
    std::filesystem::remove(lock_, ignored);
}

TeamBoard BoardFile::load() const
{
    const auto status = std::filesystem::symlink_status(path_);
    if (!std::filesystem::exists(status)) {
        return {};
    }
    if (!std::filesystem::is_regular_file(status)) {
        throw std::runtime_error("The board path must be a regular file: " + display_path(path_));
    }
    std::ifstream input{path_};
    if (!input) {
        throw std::runtime_error("Cannot open the board file: " + display_path(path_));
    }
    input.imbue(std::locale::classic());
    try {
        TeamBoard board;
        input >> board;
        return board;
    } catch (const std::invalid_argument& error) {
        throw std::runtime_error("Invalid board file " + display_path(path_) + ": " + error.what());
    }
}

void BoardFile::save(const TeamBoard& board) const
{
    std::ofstream output{staging_};
    output.exceptions(std::ios::failbit | std::ios::badbit);
    output.imbue(std::locale::classic());
    output << board;
    output.close();
    // Commit the staged file after its buffered output has been written successfully.
    std::filesystem::rename(staging_, path_);
}

}  // namespace team_board
