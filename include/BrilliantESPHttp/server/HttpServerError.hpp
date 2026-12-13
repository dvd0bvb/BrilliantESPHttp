/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

/**
 * @file HttpServerError.hpp
 * @brief std::error_code support for ESP-IDF HTTP server errors.
 */

#pragma once

#include <system_error>

#include "esp_err.h"

namespace brilliant::ESPHttp {

  /**
   * @brief Wraps an ESP-IDF error for use with std::error_code.
   */
  struct HttpServerErrc {
    /** @brief ESP-IDF error value. */
    esp_err_t errc;
  };

  /**
   * @brief Error category for failures returned by ESP-IDF HTTP server APIs.
   */
  class HttpServerErrorCategory : public std::error_category {
  public:
    /** @brief Gets the category name. */
    [[nodiscard]] inline auto name() const noexcept -> const char* override {
      return "HttpServerError";
    }

    /**
     * @brief Gets the ESP-IDF error name for a value.
     * @param e Error value.
     * @return ESP-IDF error name.
     */
    [[nodiscard]] inline auto message(int e) const -> std::string override {
      return esp_err_to_name(e);
    }
  };

  /**
   * @brief Converts an ESP-IDF error wrapper to std::error_code.
   * @param err ESP-IDF error wrapper.
   * @return Error code in the HTTP server error category.
   */
  inline auto make_error_code(HttpServerErrc err) -> std::error_code {
    static HttpServerErrorCategory category;
    return {static_cast<int>(err.errc), category};
  }

}  // namespace brilliant::ESPHttp

namespace std {
  /** @brief Enables implicit std::error_code conversion for HttpServerErrc. */
  template <>
  struct is_error_code_enum<brilliant::ESPHttp::HttpServerErrc>
      : std::true_type {};
}  // namespace std
