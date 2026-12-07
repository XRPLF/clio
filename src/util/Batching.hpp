#pragma once

#include "util/Assert.hpp"
#include "util/Mutex.hpp"

#include <cstddef>
#include <functional>
#include <iterator>
#include <ranges>
#include <utility>
#include <vector>

namespace util {

/**
 * @brief Iterate over a container in batches
 *
 * @param container The container to iterate over
 * @param batchSize The size of each batch
 * @param fn The function to call for each batch
 */
void
forEachBatch(std::ranges::forward_range auto&& container, std::size_t batchSize, auto&& fn)
{
    ASSERT(batchSize > 0, "Batch size must be greater than 0");

    auto to = std::begin(container);
    auto const end = std::end(container);

    while (to != end) {
        auto const from = to;

        auto cnt = batchSize;
        while (to != end and cnt > 0) {
            ++to;
            --cnt;
        }

        std::invoke(fn, from, to);
    }
}

/**
 * @brief Collects records and passes them to a callback (the "sink") in groups called batches.
 *
 * Use this when records arrive a few at a time (for example, from several threads) but should be
 * written in bigger groups, so there are fewer, larger writes. If you already have all the records
 * in one container and just want to split it into groups, use @ref forEachBatch instead.
 *
 * How it works:
 * - @ref add puts records into an internal buffer.
 * - Once the buffer holds at least `batchSize` records, all of them are passed to the sink in one
 *   call and the buffer starts empty again. A batch can be bigger than `batchSize` if a single
 *   @ref add brings in many records at once.
 * - When no more records are coming, call @ref flush to pass any leftover records (fewer than
 *   `batchSize`) to the sink. Records still in the buffer are never written unless you call it.
 * - @ref add and @ref flush can be called from several threads at the same time.
 * - The sink is called after the internal lock is released, so other threads can keep adding
 *   records while a batch is being written.
 *
 * @tparam RecordType The type of record being collected.
 */
template <typename RecordType>
class BatchBuffer {
    util::Mutex<std::vector<RecordType>> buffer_;
    std::size_t batchSize_;
    std::function<void(std::vector<RecordType> const&)> sink_;

public:
    /**
     * @brief Construct a batch buffer.
     *
     * @param batchSize How many records to collect before passing them to the sink; must be greater
     * than zero.
     * @param sink The callback that receives each batch, including the leftover records passed on
     * by @ref flush.
     */
    BatchBuffer(std::size_t batchSize, std::function<void(std::vector<RecordType> const&)> sink)
        : batchSize_{batchSize}, sink_{std::move(sink)}
    {
        ASSERT(batchSize_ > 0, "Batch size must be greater than 0");
    }

    /**
     * @brief Add records to the buffer, and pass the buffer to the sink once it holds at least
     * `batchSize` records.
     *
     * @param records The records to add; they are moved into the buffer.
     */
    void
    add(std::vector<RecordType> records)
    {
        std::vector<RecordType> batch;
        {
            auto buffer = buffer_.lock();
            buffer->insert(
                buffer->end(),
                std::make_move_iterator(records.begin()),
                std::make_move_iterator(records.end())
            );
            if (buffer->size() < batchSize_)
                return;
            batch = std::exchange(*buffer, {});
        }
        sink_(batch);
    }

    /**
     * @brief Pass any leftover records in the buffer to the sink. Call this once no more records
     * are coming.
     *
     * Does not call the sink if the buffer is empty.
     */
    void
    flush()
    {
        std::vector<RecordType> batch;
        {
            auto buffer = buffer_.lock();
            batch = std::exchange(*buffer, {});
        }
        if (not batch.empty())
            sink_(batch);
    }
};

}  // namespace util
