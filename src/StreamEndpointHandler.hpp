/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

/**
 * @file StreamEndpointHandler.hpp
 * @brief Shared response implementation for streaming endpoint handlers.
 */

#pragma once

#include <istream>
#include <system_error>

#include "BrilliantESPHttp/server/EndpointHandler.hpp"
#include "BrilliantESPHttp/server/ServeStatic.hpp"
#include "esp_err.h"
#include "esp_http_server.h"

namespace brilliant::ESPHttp {

  /**
   * @brief Shared response logic for endpoints serving stream content.
   */
  class StreamEndpointHandler : public EndpointHandler {
  public:
    /**
     * @brief Creates a stream handler with the supplied response options.
     * @param options Content type and encoding response options.
     */
    StreamEndpointHandler(StaticContentOptions options);

    /**
     * @brief Sends stream contents as the HTTP response body.
     * @param req HTTP request receiving the response.
     * @param is Input stream to read and serve.
     * @return An ESP-IDF result from sending the response.
     */
    auto handle(httpd_req_t* req, std::istream& is) -> esp_err_t;

  private:
    /** @brief Response headers applied to served stream content. */
    StaticContentOptions _options;
  };

}  // namespace brilliant::ESPHttp