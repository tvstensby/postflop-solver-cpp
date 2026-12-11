// Reads the game files written by poker-tools exporters and builds the corresponding game.
// Format: "poker-tools/game" versions 1 to 4. A game can also be put together from a game tree
// file ("poker-tools/tree" version 1, written by poker-tools' game-tree-builder), a range file
// (see read_range_file) and a board given on the command line. The tree file has the same tree
// parts as a game file, but no board, ranges, source or start node.
//
// The file describes the game in this library's own terms:
//   - treeConfig: initial state, starting pot, effective stack and rake. The tree
//     is created without bet sizes, so every node starts with check, or fold and
//     call, and the bets are added from addLines.
//   - addLines / removeLines: lines in Action::to_string notation ("Bet(4500)",
//     "Raise(10500)", "AllIn(40000)", "Call", ...), applied in order.
//   - board: { "flop": "KcQdJs", "turn": null, "river": null } in versions 1 to 3. A
//     non-empty array of such boards in version 4: the same tree and ranges are solved on
//     each of them.
//   - ranges: in GTO+ syntax (see gto_range.hpp) from version 2, in Range::parse
//     syntax in version 1.
//   - nodes: every action node with its history, actions and pot, used to check
//     that the tree was rebuilt as intended.
//   - riskPremiumPercent: optional, { "OOP": percent, "IP": percent }, the ICM risk premiums
//     the ranges were solved under (see README.md, "Risk premium"). It sits alongside the
//     ranges rather than in treeConfig, and a range file's premiums replace a game file's just
//     as its ranges do. Absent means chip EV. The command line overrides both.
// All amounts are integers: GTO+ chips times chipScale.
#pragma once

#include <pfs/action_tree.hpp>
#include <pfs/card_config.hpp>
#include <pfs/result.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace pfs_solver {

struct GameFileNode {
    std::string id;      // GTO+ node id, e.g. "OOP:6"
    std::string street;  // "flop", "turn" or "river"
    size_t player = 0;
    int64_t pot = 0;
    std::vector<pfs::Action> history;
    std::vector<std::string> actions;  // in the order of the file
};

struct Board {
    std::string flop;
    std::string turn;   // empty if not dealt
    std::string river;  // empty if not dealt
};

// The cards of the board run together, ranks in upper case and suits in lower case, e.g.
// "KcQdJsTh". Names the output files when several boards are solved.
std::string board_name(const Board& board);

struct GameFile {
    int version = 0;
    std::string source;  // the GTO+ file the game was exported from
    std::string start_id;
    double chip_scale = 1.0;
    // The boards of the game file, in its order. Empty for a tree file until set_board.
    std::vector<Board> boards;
    // The board being solved: what build_card_config uses and the output files report. The
    // readers set it to the first of boards.
    Board board;
    std::array<std::string, 2> ranges;  // [OOP, IP]
    bool gto_ranges = false;            // ranges in GTO+ syntax, else Range::parse syntax
    std::string ranges_source;          // the range file the ranges were read from, if any
    // [OOP, IP] ICM risk premiums, as percentages. TreeConfig stores them as fractions, so
    // apply_risk_premium does the conversion.
    std::array<double, 2> risk_premium_percent{};
    pfs::TreeConfig tree_config;
    std::vector<std::vector<pfs::Action>> add_lines;
    std::vector<std::vector<pfs::Action>> remove_lines;
    std::vector<GameFileNode> nodes;
};

pfs::Result<GameFile> read_game_file(const std::filesystem::path& path);

// Reads a game tree file. The game has no board and ranges yet: set_board and read_range_file
// give it those.
pfs::Result<GameFile> read_tree_file(const std::filesystem::path& path);

// Sets the board from the flop, optionally followed by the turn and the river ("KcQdJs",
// "KcQdJsTh", "KcQdJsTh2c"). The number of cards must match the street the tree starts on. The
// cards themselves are checked when the card configuration is built.
pfs::Status set_board(GameFile& file, const std::string& board);

// Copies risk_premium_percent into the tree configuration as fractions. Call it after every
// source of premiums has been read and before build_action_tree, which validates them.
void apply_risk_premium(GameFile& file);

// The bubble factor a risk premium corresponds to: losing a chip is worth this much more than
// winning one. premium is a percentage below 50.
double bubble_factor(double premium_percent);

// Replaces the game's ranges with those of a range file ("poker-tools/range" versions 1 to 3, written
// by poker-tools' hrc-analyzer --export-range), so one game tree can be solved with different
// ranges. The file has OOP and IP ranges in GTO+ syntax, and optionally the players' stacks and
// the pot (in its own chip units). Sets warning if its stack-to-pot ratio differs from the game's.
pfs::Status read_range_file(GameFile& file, const std::filesystem::path& path, std::string& warning);

// Builds the action tree and checks every node of the file against it.
pfs::Result<pfs::ActionTree> build_action_tree(const GameFile& file);

// The cards of file.board and the ranges of the file.
pfs::Result<pfs::CardConfig> build_card_config(const GameFile& file);

// Checks all of file.boards, so a mistake is found before any board is solved: the cards,
// their number for the street the tree starts on, and that no board occurs twice.
pfs::Status check_boards(const GameFile& file);

// Parses Action::to_string notation.
pfs::Result<pfs::Action> parse_action(const std::string& text);

}  // namespace pfs_solver
