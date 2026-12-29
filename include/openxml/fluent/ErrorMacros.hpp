/// @file ErrorMacros.hpp
/// @brief Optional opt-in early-return macro for openxml::fluent::Status propagation.
#pragma once

#include <openxml/fluent/Error.hpp>

#include <utility>

/// @brief Propagate a failed openxml::fluent::Status from functions returning Status or Result<T>.
/// Strictly requires a Status expression (use as_status() to explicitly discard a Result<T> value).
#define OPENXML_RETURN_IF_ERROR(expr)                                        \
    do {                                                                     \
        ::openxml::fluent::Status openxml_status_ = (expr);                  \
        if (!openxml_status_) {                                              \
            return ::std::unexpected(::std::move(openxml_status_).error());  \
        }                                                                    \
    } while (0)
