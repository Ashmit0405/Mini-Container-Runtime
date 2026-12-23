#pragma once

#include <cassert>
#include <utility>
#include <variant>
#include <optional>
#include "minirun/error.hpp"

namespace minirun {

template <typename T>
class Result {
public:
    static Result success(T value) {
        return Result(std::move(value));
    }

    static Result failure(Error error) {
        return Result(std::move(error));
    }

    [[nodiscard]]
    bool has_value() const noexcept {
        return std::holds_alternative<T>(data_);
    }

    [[nodiscard]]
    explicit operator bool() const noexcept {
        return has_value();
    }

    T& value() & {
        assert(has_value());
        return std::get<T>(data_);
    }

    const T& value() const& {
        assert(has_value());
        return std::get<T>(data_);
    }

    T&& value() && {
        assert(has_value());
        return std::get<T>(std::move(data_));
    }

    Error& error() & {
        assert(!has_value());
        return std::get<Error>(data_);
    }

    const Error& error() const& {
        assert(!has_value());
        return std::get<Error>(data_);
    }

private:
    explicit Result(T value)
        : data_(std::in_place_type<T>, std::move(value)) {}

    explicit Result(Error error)
        : data_(std::in_place_type<Error>, std::move(error)) {}

    std::variant<T, Error> data_;
};


// Specialization for functions that return no value.
template <>
class Result<void> {
public:
    static Result success() {
        return Result();
    }

    static Result failure(Error error) {
        return Result(std::move(error));
    }

    [[nodiscard]]
    bool has_value() const noexcept {
        return !error_.has_value();
    }

    [[nodiscard]]
    explicit operator bool() const noexcept {
        return has_value();
    }

    const Error& error() const& {
        assert(error_.has_value());
        return *error_;
    }

private:
    Result() = default;

    explicit Result(Error error)
        : error_(std::move(error)) {}

    std::optional<Error> error_;
};

}  // namespace minirun