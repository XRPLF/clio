#include "data/Types.hpp"
#include "etl/impl/AmendmentBlockHandler.hpp"
#include "etl/impl/Monitor.hpp"
#include "util/MockBackendTestFixture.hpp"
#include "util/MockNetworkValidatedLedgers.hpp"
#include "util/MockPrometheus.hpp"
#include "util/async/context/BasicExecutionContext.hpp"

#include <boost/signals2/connection.hpp>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <semaphore>

using namespace etl::impl;
using namespace data;

namespace {
constexpr auto kStartSeq = 123u;
constexpr auto kNoNewLedgerReportDelay = std::chrono::milliseconds(1u);
constexpr auto kTestTimeout = std::chrono::seconds(5u);
constexpr auto kCyclesWithoutStall = 50u;  // at 1ms per cycle, far beyond the report delay
}  // namespace

struct MonitorTests : util::prometheus::WithPrometheus, MockBackendTest {
protected:
    util::async::CoroExecutionContext ctx_;
    StrictMockNetworkValidatedLedgersPtr ledgers_;
    testing::StrictMock<testing::MockFunction<void(uint32_t)>> actionMock_;
    testing::StrictMock<testing::MockFunction<void()>> dbStalledMock_;

    etl::impl::Monitor monitor_ =
        etl::impl::Monitor(ctx_, backend_, ledgers_, kStartSeq, kNoNewLedgerReportDelay);
};

TEST_F(MonitorTests, ConsumesAndNotifiesForAllOutstandingSequencesAtOnce)
{
    uint8_t count = 3;
    LedgerRange const range(kStartSeq, kStartSeq + count - 1);

    std::binary_semaphore unblock(0);

    EXPECT_CALL(*ledgers_, subscribe(testing::_));
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_)).WillOnce(testing::Return(range));
    EXPECT_CALL(actionMock_, Call).Times(count).WillRepeatedly([&] {
        if (--count == 0u)
            unblock.release();
    });

    auto const subscription = monitor_.subscribeToNewSequence(actionMock_.AsStdFunction());
    monitor_.run(std::chrono::milliseconds{10});
    unblock.acquire();
}

TEST_F(MonitorTests, NotifiesForEachSequence)
{
    uint8_t count = 3;
    LedgerRange range(kStartSeq, kStartSeq);

    std::binary_semaphore unblock(0);

    EXPECT_CALL(*ledgers_, subscribe(testing::_));
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_)).Times(count).WillRepeatedly([&] {
        auto tmp = range;
        ++range.maxSequence;
        return tmp;
    });
    EXPECT_CALL(actionMock_, Call).Times(count).WillRepeatedly([&] {
        if (--count == 0u)
            unblock.release();
    });

    auto const subscription = monitor_.subscribeToNewSequence(actionMock_.AsStdFunction());
    monitor_.run(std::chrono::milliseconds{1});
    unblock.acquire();
}

TEST_F(MonitorTests, NotifiesWhenForcedByNewSequenceAvailableFromNetwork)
{
    LedgerRange const range(kStartSeq, kStartSeq);
    std::binary_semaphore unblock(0);
    std::function<void(uint32_t)> pusher;

    EXPECT_CALL(*ledgers_, subscribe(testing::_)).WillOnce([&](auto&& subscriber) {
        pusher = subscriber;
        return boost::signals2::scoped_connection();  // to keep the compiler happy
    });
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_)).WillOnce(testing::Return(range));
    EXPECT_CALL(actionMock_, Call).WillOnce([&] { unblock.release(); });

    auto const subscription = monitor_.subscribeToNewSequence(actionMock_.AsStdFunction());
    monitor_.run(std::chrono::seconds{10});  // expected to be force-invoked sooner than in 10 sec
    pusher(kStartSeq);                       // pretend network validated a new ledger
    unblock.acquire();
}

TEST_F(MonitorTests, NotifiesWhenForcedByLedgerLoaded)
{
    LedgerRange const range(kStartSeq, kStartSeq);
    std::binary_semaphore unblock(0);

    EXPECT_CALL(*ledgers_, subscribe(testing::_));
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_)).WillOnce(testing::Return(range));
    EXPECT_CALL(actionMock_, Call).WillOnce([&] { unblock.release(); });

    auto const subscription = monitor_.subscribeToNewSequence(actionMock_.AsStdFunction());
    monitor_.run(std::chrono::seconds{10});    // expected to be force-invoked sooner than in 10 sec
    monitor_.notifySequenceLoaded(kStartSeq);  // notify about newly committed ledger
    unblock.acquire();
}

TEST_F(MonitorTests, ResumesMonitoringFromNextSequenceAfterWriteConflict)
{
    constexpr uint32_t kConflictSeq = 456u;
    constexpr uint32_t kExpectedNextSeq = kConflictSeq + 1;

    LedgerRange const rangeBeforeConflict(kStartSeq, kStartSeq);
    LedgerRange const rangeAfterConflict(kExpectedNextSeq, kExpectedNextSeq);
    std::binary_semaphore unblock(0);

    EXPECT_CALL(*ledgers_, subscribe(testing::_));

    {
        testing::InSequence const seq;  // second call will produce conflict
        EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_))
            .WillOnce(testing::Return(rangeBeforeConflict));
        EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_))
            .WillRepeatedly(testing::Return(rangeAfterConflict));
    }

    EXPECT_CALL(actionMock_, Call(kExpectedNextSeq)).WillOnce([&](uint32_t seq) {
        EXPECT_EQ(seq, kExpectedNextSeq);
        unblock.release();
    });

    auto const subscription = monitor_.subscribeToNewSequence(actionMock_.AsStdFunction());
    monitor_.run(std::chrono::nanoseconds{100});
    monitor_.notifyWriteConflict(kConflictSeq);
    unblock.acquire();
}

TEST_F(MonitorTests, DbStalledChannelTriggeredWhenValidatedLedgerMissingFromDb)
{
    std::binary_semaphore unblock(0);
    std::function<void(uint32_t)> pusher;

    EXPECT_CALL(*ledgers_, subscribe(testing::_)).WillOnce([&](auto&& subscriber) {
        pusher = subscriber;
        return boost::signals2::scoped_connection();
    });
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_))
        .WillRepeatedly(testing::Return(std::nullopt));
    // The stall is re-reported every delay (1ms) until stop(), so it may fire more than once
    std::atomic_bool released = false;
    EXPECT_CALL(dbStalledMock_, Call()).Times(testing::AtLeast(1)).WillRepeatedly([&] {
        if (not released.exchange(true))
            unblock.release();
    });

    auto const subscription = monitor_.subscribeToDbStalled(dbStalledMock_.AsStdFunction());
    monitor_.run(std::chrono::nanoseconds{100});
    pusher(kStartSeq);  // network validated a ledger the DB (at kStartSeq - 1) does not have
    EXPECT_TRUE(unblock.try_acquire_for(kTestTimeout));
    monitor_.stop();
}

TEST_F(MonitorTests, OlderValidatedLedgerDoesNotHideMissingNewerOne)
{
    std::binary_semaphore unblock(0);
    std::function<void(uint32_t)> pusher;

    EXPECT_CALL(*ledgers_, subscribe(testing::_)).WillOnce([&](auto&& subscriber) {
        pusher = subscriber;
        return boost::signals2::scoped_connection();
    });
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_))
        .WillRepeatedly(testing::Return(std::nullopt));
    // The stall is re-reported every delay (1ms) until stop(), so it may fire more than once
    std::atomic_bool released = false;
    EXPECT_CALL(dbStalledMock_, Call()).Times(testing::AtLeast(1)).WillRepeatedly([&] {
        if (not released.exchange(true))
            unblock.release();
    });

    auto const subscription = monitor_.subscribeToDbStalled(dbStalledMock_.AsStdFunction());
    monitor_.run(std::chrono::nanoseconds{100});
    pusher(kStartSeq + 5);
    pusher(kStartSeq - 1);  // another source reports an older ledger that is already in the DB
    EXPECT_TRUE(unblock.try_acquire_for(kTestTimeout));
    monitor_.stop();
}

TEST_F(MonitorTests, NoDbStalledWhenNetworkHasNoNewLedgers)
{
    std::binary_semaphore unblock(0);
    std::atomic_uint32_t cycles = 0u;

    EXPECT_CALL(*ledgers_, subscribe(testing::_));
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_)).WillRepeatedly([&] {
        if (++cycles == kCyclesWithoutStall)
            unblock.release();
        return std::nullopt;
    });

    // dbStalledMock_ is a StrictMock: any call fails the test
    auto const subscription = monitor_.subscribeToDbStalled(dbStalledMock_.AsStdFunction());
    monitor_.run(std::chrono::milliseconds{1});  // many times longer than the report delay
    EXPECT_TRUE(unblock.try_acquire_for(kTestTimeout));
    monitor_.stop();
}

TEST_F(MonitorTests, NoDbStalledWhenDbHasLatestValidatedLedger)
{
    LedgerRange const range(kStartSeq, kStartSeq);
    std::binary_semaphore unblock(0);
    std::atomic_uint32_t cycles = 0u;
    std::function<void(uint32_t)> pusher;

    EXPECT_CALL(*ledgers_, subscribe(testing::_)).WillOnce([&](auto&& subscriber) {
        pusher = subscriber;
        return boost::signals2::scoped_connection();
    });
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_)).WillRepeatedly([&] {
        if (++cycles == kCyclesWithoutStall)
            unblock.release();
        return range;
    });

    // dbStalledMock_ is a StrictMock: any call fails the test
    auto const subscription = monitor_.subscribeToDbStalled(dbStalledMock_.AsStdFunction());
    monitor_.run(std::chrono::milliseconds{1});
    pusher(kStartSeq);
    EXPECT_TRUE(unblock.try_acquire_for(kTestTimeout));
    monitor_.stop();
}
