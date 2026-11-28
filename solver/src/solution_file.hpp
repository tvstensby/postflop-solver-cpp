// Writes the solved game as a solution file (format "postflop-solver/solution", version 1.2),
// specified in documentation/SolverFileFormat.md. The file holds every street and every dealt
// card, and can be read one node at a time with file seeks or HTTP range requests.
// solution_reader.hpp reads it back.
//
// Size is driven by the number of stored nodes, and a deep river tree spends nearly all of it on
// lines that are almost never played, so prune_line_percent is the setting that decides whether a
// solve is megabytes or gigabytes. detail_street and fields trade detail for size without losing
// navigability: every node keeps its Summary whatever else is left out. See "Keeping the file
// small" in README.md for measurements.
#pragma once

#include "game_file.hpp"
#include "result_file.hpp"
#include "solution_format.hpp"

#include <pfs/game.hpp>
#include <pfs/result.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace pfs_solver {

// The per-hand fields the writer may emit, as a bit per solution::FieldId. Summary is always
// written: it is what makes a node navigable, and it is about 1% of the file.
inline constexpr unsigned kFieldStrategy = 1u << static_cast<unsigned>(solution::FieldId::Strategy);
inline constexpr unsigned kFieldActionEv = 1u << static_cast<unsigned>(solution::FieldId::ActionEv);
inline constexpr unsigned kFieldWeight = 1u << static_cast<unsigned>(solution::FieldId::Weight);
inline constexpr unsigned kFieldEv = 1u << static_cast<unsigned>(solution::FieldId::Ev);
inline constexpr unsigned kFieldEquity = 1u << static_cast<unsigned>(solution::FieldId::Equity);
inline constexpr unsigned kAllFields =
    kFieldStrategy | kFieldActionEv | kFieldWeight | kFieldEv | kFieldEquity;
// Ev is left out: for the acting player it is exactly the strategy-weighted average of ActionEv,
// and the Summary carries both players' averages at every node.
inline constexpr unsigned kDefaultFields = kAllFields & ~kFieldEv;

// The default line-frequency prune. A deep tree spends almost all of its size on lines that are
// essentially never played, so this is the one setting that decides whether a river solve is
// megabytes or gigabytes. 0.1% keeps every line played at least once in a thousand hands.
inline constexpr double kDefaultPruneLinePercent = 0.1;

struct SolutionSettings {
    // The deepest street that is stored. Chance entries for later streets are NotStored.
    pfs::BoardState max_street = pfs::BoardState::River;
    // The deepest street whose nodes get per-hand fields. Nodes below it keep only their Summary,
    // so the tree stays navigable at a fraction of the size.
    pfs::BoardState detail_street = pfs::BoardState::River;
    // Which per-hand fields to write, from the kField* bits above.
    unsigned fields = kDefaultFields;
    // Store every value as a 32-bit float instead of as a 16-bit integer.
    bool full_precision = false;
    // Zlib or None. Zstd is defined by the format but not written.
    solution::Codec codec = solution::Codec::Zlib;
    // Leave out the subtree after an action the range takes less often than this.
    double prune_action_percent = 0.0;
    // Leave out nodes whose line (the product of the range frequencies of the actions leading
    // there) is played less often than this.
    double prune_line_percent = kDefaultPruneLinePercent;
    // Called after each written segment with the number of segments written so far.
    std::function<void(uint64_t)> progress;
};

struct SolutionStats {
    uint64_t file_bytes = 0;
    uint64_t segments = 0;
    uint64_t stored_nodes = 0;
    uint64_t pruned_nodes = 0;  // slots marked Pruned in the segments that were written
    uint64_t pruned_exits = 0;  // chance nodes whose following segments were left out
};

// The game must be solved. The interpreter is used to walk the tree and is back at the root
// afterwards.
pfs::Result<SolutionStats> write_solution(pfs::PostFlopGame& game, const GameFile& file,
                                          const std::string& input_name,
                                          const SolveSettings& solve_settings,
                                          const SolveStats& solve_stats,
                                          const SolutionSettings& settings,
                                          const std::filesystem::path& path);

}  // namespace pfs_solver
