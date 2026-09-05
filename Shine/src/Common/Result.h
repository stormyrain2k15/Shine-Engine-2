#pragma once

#include <optional>
#include <string>
#include <utility>

namespace Shine {

template <typename T>
class Result {
public:
    static Result Success(T value) {
        Result result;
        result.value_.emplace(std::move(value));
        return result;
    }

    static Result Failure(std::string error) {
        Result result;
        result.error_ = std::move(error);
        return result;
    }

    [[nodiscard]] bool ok() const noexcept { return value_.has_value(); }
    explicit operator bool() const noexcept { return ok(); }

    [[nodiscard]] const T& value() const& { return value_.value(); }
    [[nodiscard]] T& value() & { return value_.value(); }
    [[nodiscard]] T&& value() && { return std::move(value_).value(); }
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

private:
    std::optional<T> value_;
    std::string error_;
};

}
