#pragma once

#include <string>

namespace pattern {

enum class Severity {
    error,
    warning
};

enum class ErrorCode {
    invalid_argument,
    outside_domain,
    not_found,
    invalid_topology,
    unsupported_operation,
    numerical_failure,
    io_failure
};

struct Diagnostic {
    ErrorCode code;
    Severity severity;
    std::string message;
};

}  // namespace pattern
