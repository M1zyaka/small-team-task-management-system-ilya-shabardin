#pragma once

#include "team_board/model.hpp"

#include <filesystem>
#include <iosfwd>

namespace team_board {

/// Write a version 1 snapshot to a stream.
std::ostream& operator<<(std::ostream& output, const TeamBoard& board);
/// Read a complete snapshot. A malformed snapshot throws without changing board.
std::istream& operator>>(std::istream& input, TeamBoard& board);

/// Holds a board's lock while a caller reads, changes, and writes the snapshot.
class BoardFile {
public:
    /// Acquire the lock for this path and release it when the object is destroyed.
    explicit BoardFile(std::filesystem::path path);
    ~BoardFile() noexcept;

    BoardFile(const BoardFile&) = delete;
    BoardFile& operator=(const BoardFile&) = delete;

    /// Read a validated board from disk or supply an empty board if the file is absent.
    [[nodiscard]] TeamBoard load() const;
    /// Write the board to a staging file before replacing the current snapshot.
    void save(const TeamBoard& board) const;

private:
    std::filesystem::path path_;
    std::filesystem::path lock_;
    std::filesystem::path staging_;
};

}  // namespace team_board
