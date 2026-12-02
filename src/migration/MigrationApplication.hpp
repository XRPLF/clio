#pragma once

#include "data/LedgerCache.hpp"
#include "migration/MigrationManagerInterface.hpp"
#include "util/config/ConfigDefinition.hpp"

#include <memory>
#include <string>
#include <variant>

namespace app {

/**
 * @brief The command to run for migration framework
 */
struct MigrateSubCmd {
    /**
     * @brief Check the status of the migrations
     */
    struct Status {};
    /**
     * @brief Run a migration
     */
    struct Migration {
        std::string migratorName;  ///< Name of the migrator to run
    };

    std::variant<Status, Migration> state;  ///< The requested subcommand

    /**
     * @brief Helper function to create a status command
     *
     * @return Cmd object containing the status command
     */
    static MigrateSubCmd
    status()
    {
        return MigrateSubCmd{Status{}};
    }

    /**
     * @brief Helper function to create a migration command
     *
     * @param name The name of the migration to run
     * @return Cmd object containing the migration command
     */
    static MigrateSubCmd
    migration(std::string const& name)
    {
        return MigrateSubCmd{Migration{name}};
    }
};

/**
 * @brief The migration application class
 */
class MigratorApplication {
    std::string option_;
    std::shared_ptr<migration::MigrationManagerInterface> migrationManager_;
    MigrateSubCmd cmd_;
    data::LedgerCache cache_;

public:
    /**
     * @brief Construct a new MigratorApplication object
     *
     * @param config The configuration of the application
     * @param command The command to run
     */
    MigratorApplication(util::config::ClioConfigDefinition const& config, MigrateSubCmd command);

    /**
     * @brief Construct a new MigratorApplication object with an already-built migration manager.
     *
     * This overload bypasses backend/manager creation from config and is primarily intended for
     * tests that inject a mock manager.
     *
     * @param command The command to run
     * @param migrationManager The migration manager to use
     */
    MigratorApplication(
        MigrateSubCmd command,
        std::shared_ptr<migration::MigrationManagerInterface> migrationManager
    );

    /**
     * @brief Run the application
     *
     * @return exit code
     */
    int
    run();

private:
    int
    printStatus();

    int
    migrate(std::string const& name);
};
}  // namespace app
