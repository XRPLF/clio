#pragma once

#include "data/BackendInterface.hpp"
#include "migration/cassandra/CassandraMigrationBackend.hpp"
#include "migration/cassandra/MPTTransactionHistoryMigrator.hpp"
#include "migration/impl/MigrationInspectorBase.hpp"
#include "migration/impl/MigrationManagerBase.hpp"
#include "migration/impl/MigratorsRegister.hpp"

namespace migration::cassandra {

namespace impl {

// Register migrators here
// MigratorsRegister<BackendType, ExampleMigrator>
template <typename BackendType>
using CassandraSupportedMigrators = migration::impl::
    MigratorsRegister<BackendType, migration::cassandra::MPTTransactionHistoryMigrator>;

//  Instantiates with the backend which supports actual migration running
using MigrationProcessor = CassandraSupportedMigrators<CassandraMigrationBackend>;

// Instantiates with backend interface, it doesn't support actual migration. But it can be used to
// inspect the migrators status
using MigrationQuerier = CassandraSupportedMigrators<data::BackendInterface>;

}  // namespace impl

/**
 * @brief Inspector reporting the status of the registered Cassandra migrators without running them
 */
using CassandraMigrationInspector = migration::impl::MigrationInspectorBase<impl::MigrationQuerier>;

/**
 * @brief Manager able to run the registered Cassandra migrators
 */
using CassandraMigrationManager = migration::impl::MigrationManagerBase<impl::MigrationProcessor>;

}  // namespace migration::cassandra
