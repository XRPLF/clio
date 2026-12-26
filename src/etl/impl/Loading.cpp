#include "etl/impl/Loading.hpp"

#include "data/BackendInterface.hpp"
#include "etl/AmendmentBlockHandlerInterface.hpp"
#include "etl/LoaderInterface.hpp"
#include "etl/Models.hpp"
#include "etl/RegistryInterface.hpp"
#include "etl/SystemState.hpp"
#include "util/Assert.hpp"
#include "util/Constants.hpp"
#include "util/LedgerUtils.hpp"
#include "util/Profiler.hpp"
#include "util/log/Logger.hpp"

#include <xrpl/protocol/LedgerHeader.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace etl::impl {

Loader::Loader(
    std::shared_ptr<BackendInterface> backend,
    std::shared_ptr<RegistryInterface> registry,
    std::shared_ptr<AmendmentBlockHandlerInterface> amendmentBlockHandler,
    std::shared_ptr<SystemState> state
)
    : backend_(std::move(backend))
    , registry_(std::move(registry))
    , amendmentBlockHandler_(std::move(amendmentBlockHandler))
    , state_(std::move(state))
{
}

std::expected<void, LoaderError>
Loader::load(model::LedgerData const& data)
{
    auto const giveUpWriting = [this] {
        state_->writeCommandSignal(SystemState::WriteCommand::StopWriting);
        state_->isWriterDecidingFallback = true;
    };

    // Another node wrote to the database. This triggers the fallback mechanism and stops this node
    // from writing
    auto const onWriteConflict = [&] {
        giveUpWriting();
        LOG(log_.warn()) << "Another node wrote a ledger into the DB - we have a write conflict";
        return std::unexpected(LoaderError::WriteConflict);
    };

    // The range in memory only covers ledgers that are already in the cache, so Monitor can safely
    // continue after data.seq
    auto const isAlreadyWritten = [&] {
        auto const range = backend_->fetchLedgerRange();
        return range.has_value() and range->maxSequence >= data.seq;
    };

    if (state_->isWriting and isAlreadyWritten())
        return onWriteConflict();

    try {
        // Perform cache updates and all writes from extensions
        // TODO: maybe this readonly logic should be removed?
        registry_->dispatch(data);

        // Only a writer should attempt to commit to DB
        // This is also where conflicts with other writer nodes will be detected
        if (state_->isWriting) {
            auto [success, duration] = ::util::timed<std::chrono::milliseconds>([&] {
                return backend_->finishWrites(data.seq);
            });
            LOG(log_.info()) << "Finished writes to DB for " << data.seq << ": "
                             << (success ? "YES" : "NO") << "; took " << duration << "ms";

            if (not success)
                return onWriteConflict();
        }
    } catch (std::runtime_error const& e) {
        LOG(log_.fatal()) << "Failed to load " << data.seq << ": " << e.what();
        amendmentBlockHandler_->notifyAmendmentBlocked();
        return std::unexpected(LoaderError::AmendmentBlocked);
    } catch (std::exception const& e) {
        LOG(log_.error()) << "Failed to load " << data.seq << ": " << e.what();

        if (state_->isWriting) {
            // Another node may have taken over while this one was blocked in dispatch
            if (isAlreadyWritten())
                return onWriteConflict();

            // The loader stops after an error, so this node can't stay the writer
            giveUpWriting();
        }
        return std::unexpected(LoaderError::LoadFailed);
    }

    return {};
};

void
Loader::onInitialLoadGotMoreObjects(
    uint32_t seq,
    std::vector<model::Object> const& data,
    std::optional<std::string> lastKey
)
{
    static constexpr std::size_t kLogStride = 1000u;
    static auto const kInitialLoadStartTime = std::chrono::steady_clock::now();

    try {
        LOG(log_.trace()) << "On initial load: got more objects for seq " << seq
                          << ". size = " << data.size();
        registry_->dispatchInitialObjects(
            seq,
            data,
            std::move(lastKey).value_or(
                std::string{}
            )  // TODO: perhaps use optional all the way to extensions?
        );

        initialLoadWrittenObjects_ += data.size();
        ++initialLoadWrites_;
        if (initialLoadWrites_ % kLogStride == 0u && initialLoadWrites_ != 0u) {
            auto const elapsedSinceStart = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - kInitialLoadStartTime
            );
            auto const elapsedSeconds =
                elapsedSinceStart.count() / static_cast<double>(util::kMillisecondsPerSecond);
            auto const objectsPerSecond = elapsedSeconds > 0.0
                ? static_cast<double>(initialLoadWrittenObjects_) / elapsedSeconds
                : 0.0;

            LOG(log_.info()) << "Wrote " << initialLoadWrittenObjects_
                             << " initial ledger objects so far with average rate of "
                             << objectsPerSecond << " objects per second";
        }

    } catch (std::runtime_error const& e) {
        LOG(log_.fatal()) << "Failed to load initial objects for " << seq << ": " << e.what();
        amendmentBlockHandler_->notifyAmendmentBlocked();
    }
}

std::optional<xrpl::LedgerHeader>
Loader::loadInitialLedger(model::LedgerData const& data)
{
    try {
        if (auto const rng = backend_->hardFetchLedgerRangeNoThrow(); rng.has_value()) {
            ASSERT(false, "Database is not empty");
            return std::nullopt;
        }

        LOG(log_.debug()) << "Deserialized ledger header. " << ::util::toString(data.header);

        auto const seconds = ::util::timed<std::chrono::seconds>([this, &data] {
            registry_->dispatchInitialData(data);
        });
        LOG(log_.info()) << "Dispatching initial data and submitting all writes took " << seconds
                         << " seconds.";

        backend_->finishWrites(data.seq);
        LOG(log_.debug()) << "Loaded initial ledger";

        return {data.header};
    } catch (std::runtime_error const& e) {
        LOG(log_.fatal()) << "Failed to load initial ledger " << data.seq << ": " << e.what();
        amendmentBlockHandler_->notifyAmendmentBlocked();
        return std::nullopt;
    }
}

}  // namespace etl::impl
