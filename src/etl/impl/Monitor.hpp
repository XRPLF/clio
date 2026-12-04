#pragma once

#include "data/BackendInterface.hpp"
#include "etl/MonitorInterface.hpp"
#include "etl/NetworkValidatedLedgersInterface.hpp"
#include "etl/impl/DbStallDetector.hpp"
#include "util/Mutex.hpp"
#include "util/async/AnyExecutionContext.hpp"
#include "util/async/AnyOperation.hpp"
#include "util/async/AnyStrand.hpp"
#include "util/log/Logger.hpp"

#include <boost/signals2/connection.hpp>
#include <xrpl/protocol/TxFormats.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

namespace etl::impl {

class Monitor : public MonitorInterface {
    util::async::AnyStrand strand_;
    std::shared_ptr<BackendInterface> backend_;
    std::shared_ptr<NetworkValidatedLedgersInterface> validatedLedgers_;

    std::atomic_uint32_t nextSequence_;
    // Highest sequence validated by the network as seen via the subscription; 0 if none seen yet.
    // Atomic so the subscription callback, which runs while NetworkValidatedLedgers holds its own
    // mutex, never has to take updateData_.
    std::atomic_uint32_t latestValidatedSeq_{0u};
    std::optional<util::async::AnyOperation<void>> repeatedTask_;
    std::optional<boost::signals2::scoped_connection>
        subscription_;  // network validated ledgers subscription

    NewSequenceSignalType notificationChannel_;
    DbStalledSignalType dbStalledChannel_;

    struct UpdateData {
        DbStallDetector stallDetector;
        uint32_t lastSeenMaxSeqInDb = 0u;
    };

    util::Mutex<UpdateData> updateData_;

    util::Logger log_{"ETL"};

public:
    Monitor(
        util::async::AnyExecutionContext ctx,
        std::shared_ptr<BackendInterface> backend,
        std::shared_ptr<NetworkValidatedLedgersInterface> validatedLedgers,
        uint32_t startSequence,
        std::chrono::steady_clock::duration dbStalledReportDelay
    );
    ~Monitor() override;

    void
    notifySequenceLoaded(uint32_t seq) override;

    void
    notifyWriteConflict(uint32_t seq) override;

    void
    run(std::chrono::steady_clock::duration repeatInterval) override;

    void
    stop() override;

    boost::signals2::scoped_connection
    subscribeToNewSequence(NewSequenceSignalType::slot_type const& subscriber) override;

    boost::signals2::scoped_connection
    subscribeToDbStalled(DbStalledSignalType::slot_type const& subscriber) override;

private:
    void
    onNextSequence(uint32_t seq);

    void
    doWork();
};

}  // namespace etl::impl
