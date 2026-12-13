/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

/**
 * @file HttpTestUtils.hpp
 * @brief Helpers for HTTP integration tests.
 */

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "esp_http_client.h"

namespace handler_test {

  /** @brief Captured status, response body, and selected response headers. */
  struct Response {
    /** @brief HTTP status code, or -1 if the request has not completed. */
    int status{-1};

    /** @brief Response body, including arbitrary binary bytes. */
    std::string body;

    /** @brief Content-Type response header value. */
    std::string contentType;

    /** @brief Content-Encoding response header value. */
    std::string contentEncoding;
  };

  /**
   * @brief Captures response data and selected headers from HTTP client events.
   * @param event ESP-IDF HTTP client event.
   * @return ESP_OK.
   */
  inline auto captureHttpClientEvent(esp_http_client_event_t* event)
      -> esp_err_t {
    auto response = static_cast<Response*>(event->user_data);
    if (event->event_id == HTTP_EVENT_ON_DATA && event->data_len > 0) {
      response->body.append(static_cast<const char*>(event->data),
                            event->data_len);
    } else if (event->event_id == HTTP_EVENT_ON_HEADER &&
               event->header_key != nullptr && event->header_value != nullptr &&
               std::string_view{event->header_key} == "Content-Type") {
      response->contentType = event->header_value;
    } else if (event->event_id == HTTP_EVENT_ON_HEADER &&
               event->header_key != nullptr && event->header_value != nullptr &&
               std::string_view{event->header_key} == "Content-Encoding") {
      response->contentEncoding = event->header_value;
    }
    return ESP_OK;
  }

  /**
   * @brief Sends an HTTP request to the local test server.
   * @param path URI path to request.
   * @param method HTTP method to use.
   * @param response Receives the status, body, and selected headers.
   * @return An ESP-IDF result from performing the request.
   */
  inline auto request(std::string_view path, esp_http_client_method_t method,
                      Response& response) -> esp_err_t {
    std::string url{"http://127.0.0.1:80"};
    url.append(path.data(), path.size());

    esp_http_client_config_t config{};
    config.url = url.c_str();
    config.event_handler = &captureHttpClientEvent;
    config.user_data = &response;
    config.timeout_ms = 5000;

    auto client = esp_http_client_init(&config);
    if (client == nullptr) {
      return ESP_ERR_NO_MEM;
    }

    if (const auto result = esp_http_client_set_method(client, method);
        result != ESP_OK) {
      esp_http_client_cleanup(client);
      return result;
    }

    const auto result = esp_http_client_perform(client);
    if (result == ESP_OK) {
      response.status = esp_http_client_get_status_code(client);
    }
    esp_http_client_cleanup(client);
    return result;
  }

  /**
   * @brief Sends a GET request to the local test server.
   * @param path URI path to request.
   * @param response Receives the response.
   * @return An ESP-IDF result from performing the request.
   */
  inline auto requestGet(std::string_view path,
                         Response& response) -> esp_err_t {
    return request(path, HTTP_METHOD_GET, response);
  }

  /**
   * @brief Sends a POST request to the local test server.
   * @param path URI path to request.
   * @param response Receives the response.
   * @return An ESP-IDF result from performing the request.
   */
  inline auto requestPost(std::string_view path,
                          Response& response) -> esp_err_t {
    return request(path, HTTP_METHOD_POST, response);
  }

  /**
   * @brief Copies string bytes into a byte vector without text interpretation.
   * @param content Source bytes.
   * @return Byte-for-byte copy of the input.
   */
  inline auto bytesFrom(std::string_view content) -> std::vector<std::byte> {
    std::vector<std::byte> result;
    result.reserve(content.size());
    for (const auto character : content) {
      result.push_back(
          static_cast<std::byte>(static_cast<unsigned char>(character)));
    }
    return result;
  }

}  // namespace handler_test
