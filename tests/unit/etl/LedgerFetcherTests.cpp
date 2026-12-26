#include "data/Types.hpp"
#include "etl/impl/LedgerFetcher.hpp"
#include "util/MockBackendTestFixture.hpp"
#include "util/MockLoadBalancer.hpp"
#include "util/MockPrometheus.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace {
constexpr uint32_t kSeq = 100;
}  // namespace

struct LedgerFetcherTests : util::prometheus::WithPrometheus, MockBackendTest {
protected:
    LedgerFetcherTests()
    {
        backend_->cache().update(std::vector<data::LedgerObject>{}, kSeq, false);
        backend_->cache().setFull();
    }

    std::shared_ptr<testing::StrictMock<MockLoadBalancer>> balancer_ =
        std::make_shared<testing::StrictMock<MockLoadBalancer>>();
    etl::impl::LedgerFetcher fetcher_{backend_, balancer_};
};

TEST_F(LedgerFetcherTests, DoesNotRequestNeighborsWhenCacheIsFull)
{
    EXPECT_CALL(*balancer_, fetchLedger(kSeq + 1, true, false, testing::_))
        .WillOnce(testing::Return(std::nullopt));
    EXPECT_FALSE(fetcher_.fetchDataAndDiff(kSeq + 1).has_value());
}

// CorruptionDetector disables a cache that is already full, and it still reports full after that
TEST_F(LedgerFetcherTests, RequestsNeighborsWhenFullCacheIsDisabled)
{
    backend_->cache().setDisabled();
    ASSERT_TRUE(backend_->cache().isFull());

    EXPECT_CALL(*balancer_, fetchLedger(kSeq + 1, true, true, testing::_))
        .WillOnce(testing::Return(std::nullopt));
    EXPECT_FALSE(fetcher_.fetchDataAndDiff(kSeq + 1).has_value());
}
