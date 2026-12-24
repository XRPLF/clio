#pragma once

#include <boost/log/core/core.hpp>
#include <fmt/base.h>

#include <functional>
#include <string_view>
#ifndef CLIO_WITHOUT_STACKTRACE
#include <boost/stacktrace.hpp>
#include <boost/stacktrace/stacktrace.hpp>
#endif  // CLIO_WITHOUT_STACKTRACE
#include <fmt/format.h>

#include <cstdlib>

namespace util::impl {

class OnAssert {
public:
    using ActionType = std::function<void(std::string_view)>;

private:
    static ActionType action;

public:
    static void
    call(std::string_view message);

    static void
    setAction(ActionType newAction);

    static void
    resetAction();

private:
    static void
    defaultAction(std::string_view message);
};

/**
 * @brief Convert the condition of an assertion to bool.
 *
 * Casting in the macro itself would make GCC's -Wuseless-cast warn whenever the condition is
 * already a bool.
 *
 * @tparam T The type of the condition
 * @param condition The condition to convert
 * @return The condition as a bool
 */
template <typename T>
[[nodiscard]] constexpr bool
toBool(T const& condition)
{
    return static_cast<bool>(condition);
}

/**
 * @brief Assert that a condition is true
 * @note Calls std::exit if the condition is false
 *
 * @tparam Args The format argument types
 * @param location The location of the assertion
 * @param expression The expression to assert
 * @param condition The condition to assert
 * @param format The format string
 * @param args The format arguments
 */
template <typename... Args>
constexpr void
assertImpl(
    std::source_location const location,
    char const* expression,
    bool const condition,
    fmt::format_string<Args...> format,
    Args&&... args
)
{
    if (!condition) {
#ifndef CLIO_WITHOUT_STACKTRACE
        auto const resultMessage = fmt::format(
            "Assertion '{}' failed at {}:{}:\n{}\nStacktrace:\n{}",
            expression,
            location.file_name(),
            location.line(),
            fmt::format(format, std::forward<Args>(args)...),
            boost::stacktrace::to_string(boost::stacktrace::stacktrace())
        );
#else
        auto const resultMessage = fmt::format(
            "Assertion '{}' failed at {}:{}:\n{}",
            expression,
            location.file_name(),
            location.line(),
            fmt::format(format, std::forward<Args>(args)...)
        );
#endif

        OnAssert::call(resultMessage);
    }
}

}  // namespace util::impl

/**
 * @brief Assert that a condition holds; on failure, pass a message with the expression, source
 * location and formatted description to the assertion handler (by default: log and exit).
 *
 * @param condition The condition to check
 * @param ... A fmt format string followed by its arguments, describing the failure
 */
#define ASSERT(condition, ...)                                                                  \
    util::impl::assertImpl(                                                                     \
        std::source_location::current(), #condition, util::impl::toBool(condition), __VA_ARGS__ \
    )
