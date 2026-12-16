#pragma once

#include "data/BackendInterface.hpp"
#include "data/Types.hpp"
#include "etl/impl/BaseCursorProvider.hpp"

#include <boost/algorithm/string/predicate.hpp>
#include <boost/asio/io_context.hpp>
#include <xrpl/basics/base_uint.h>
#include <xrpl/basics/strHex.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <ranges>
#include <string>
#include <vector>

namespace etl::impl {

class CursorFromFixDiffNumProvider : public BaseCursorProvider {
    std::shared_ptr<BackendInterface> backend_;

    size_t numDiffs_;

public:
    CursorFromFixDiffNumProvider(std::shared_ptr<BackendInterface> backend, size_t numDiffs)
        : backend_{std::move(backend)}, numDiffs_{numDiffs}
    {
    }

    [[nodiscard]] std::vector<CursorPair>
    getCursors(uint32_t const seq) const override
    {
        namespace rg = std::ranges;
        namespace vs = std::views;

        auto diffs = std::vector<data::LedgerObject>{};

        auto const append = [](auto&& a, auto&& b) {
            a.insert(std::end(a), std::begin(b), std::end(b));
        };
        auto const fetchDiff = [this, seq](uint32_t offset) {
            return data::synchronousAndRetryOnTimeout([this, seq, offset](auto yield) {
                return backend_->fetchLedgerDiff(seq - offset, yield);
            });
        };

        // Ledger sequences start at 1, so there are fewer than numDiffs_ ledgers up to a small seq
        auto const numDiffs = std::min(numDiffs_, static_cast<size_t>(seq));
        rg::for_each(vs::iota(0u, numDiffs), [&](auto i) { append(diffs, fetchDiff(i)); });
        rg::sort(diffs, [](auto const& a, auto const& b) {
            return a.key < b.key or (a.key == b.key and std::size(a.blob) < std::size(b.blob));
        });

        auto const [removalCursor, last] =
            rg::unique(diffs, [](auto const& a, auto const& b) { return a.key == b.key; });
        diffs.erase(removalCursor, last);

        std::vector<xrpl::uint256> cursors{data::kFirstKey};
        rg::copy(
            diffs                                                                   //
                | vs::filter([](auto const& obj) { return not obj.blob.empty(); })  //
                | vs::transform([](auto const& obj) { return obj.key; }),
            std::back_inserter(cursors)
        );
        cursors.push_back(data::kLastKey);  // last pair should cover the remaining range

        std::vector<CursorPair> pairs;
        pairs.reserve(cursors.size());

        // FIXME: this should be `cursors | vs::pairwise` (C++23)
        std::transform(
            std::begin(cursors),
            std::prev(std::end(cursors)),
            std::next(std::begin(cursors)),
            std::back_inserter(pairs),
            [](auto&& a, auto&& b) -> CursorPair { return {a, b}; }
        );

        return pairs;
    }
};

}  // namespace etl::impl
