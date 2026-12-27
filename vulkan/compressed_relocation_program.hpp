// Derived from Vulformer PR #512 (Boost Software License 1.0).
#pragma once

#include "compressed_relocation.hpp"

namespace relocation_vk::schedule {

// Limits apply to speculative compilation only. The complete reduction and
// compressed cursor remain valid without expanding the dynamic copy count.
inline constexpr std::size_t max_commands = 16384, max_records = 8 * max_commands;
inline constexpr std::size_t max_transfers = max_records;
inline constexpr std::uint64_t workgroup_units = 128, tile_units = 4096;
struct BudgetExceeded {};

// A 128-byte push block holds the word count, length and 15 addresses.
// Return one for an ordinary operation, zero only for an empty span.
inline constexpr std::size_t max_chain_links = 14;
std::size_t copy_chain_size(std::span<const CompressedRelocationPartition::Transfer> ops);


// Reduce a fresh, completed interval mapping. Return the surviving bands
// in reverse source order. A zero threshold completes the original DAG.
std::vector<CompressedRelocation::Group> reduce(CompressedRelocation &stage,
                                               std::uint64_t threshold);

// Capacity and the inclusive extra write allowance are in transfer units.
// Compile from validated intervals without ever addressing device storage.
CompressedRelocationPartition::Program compile(const CompressedRelocation &plan,
                                              std::uint64_t capacity,
                                              std::uint64_t extra_writes,
                                              std::span<const std::uint64_t> stops = {},
                                              bool repeat_blocking = true);

// Compare complete Snapshot and eligible Reuse summaries, expanding only
// the selected schedule within the coordinator's scratch and write grant.
CompressedRelocationPartition::Program select_program(const CompressedRelocation &plan,
                                                     std::uint64_t capacity,
                                                     std::uint64_t extra_writes,
                                                     const Options &options);

} // namespace relocation_vk::schedule
