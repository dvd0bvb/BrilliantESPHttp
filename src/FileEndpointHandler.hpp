/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

/**
 * @file FileEndpointHandler.hpp
 * @brief Internal endpoint handler for filesystem-backed content.
 */

#pragma once

#include <system_error>

#include "BrilliantESPHttp/server/ServeStatic.hpp"
#include "StreamEndpointHandler.hpp"
#include "esp_err.h"
#include "esp_http_server.h"

namespace brilliant::ESPHttp {

  /**
   * @brief Endpoint handler serving a filesystem file as a response stream.
   */
  class FileEndpointHandler : public StreamEndpointHandler {
  public:
    /**
     * @brief Creates a file handler.
     * @param path Filesystem path to serve.
     * @param options Response content type and encoding.
     */
    FileEndpointHandler(const std::filesystem::path& path,
                        StaticContentOptions options);

    /**
     * @brief Registers this handler as an HTTP URI handler.
     * @param server ESP-IDF server handle.
     * @param uriConfig URI configuration to populate and register.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    auto registerMyself(httpd_handle_t server,
                        httpd_uri_t& uriConfig) -> std::error_code override;

    /**
     * @brief Opens the file and serves it in response to a request.
     * @param req HTTP request to handle.
     * @return An ESP-IDF result from opening or serving the file.
     */
    static auto handleRequest(httpd_req_t* req) -> esp_err_t;

  private:
    /** @brief Filesystem path served by this endpoint. */
    std::filesystem::path _path;
  };

}  // namespace brilliant::ESPHttp