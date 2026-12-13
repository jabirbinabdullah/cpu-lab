// SPDX-License-Identifier: GPL-2.0-only
// A small "value or error message" type, so engine failures are reported, never thrown.
#pragma once

#include <string>
#include <utility>
#include <variant>

namespace cpulab {

struct Error {
    std::string message;
};

template <class T> class Expected {
  public:
    Expected(T value) : data_(std::move(value)) {}     // NOLINT(google-explicit-constructor)
    Expected(Error error) : data_(std::move(error)) {} // NOLINT(google-explicit-constructor)

    [[nodiscard]] bool ok() const noexcept { return std::holds_alternative<T>(data_); }
    explicit operator bool() const noexcept { return ok(); }

    [[nodiscard]] const T& value() const& { return std::get<T>(data_); }
    [[nodiscard]] T& value() & { return std::get<T>(data_); }
    [[nodiscard]] T&& value() && { return std::get<T>(std::move(data_)); }
    [[nodiscard]] const std::string& error() const { return std::get<Error>(data_).message; }

    const T& operator*() const& { return value(); }
    const T* operator->() const { return &value(); }

  private:
    std::variant<T, Error> data_;
};

/// Result of an operation that returns nothing on success.
class Status {
  public:
    Status() = default;
    Status(Error error) : error_(std::move(error.message)), failed_(true) {} // NOLINT
    [[nodiscard]] bool ok() const noexcept { return !failed_; }
    explicit operator bool() const noexcept { return ok(); }
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

  private:
    std::string error_;
    bool failed_ = false;
};

} // namespace cpulab
