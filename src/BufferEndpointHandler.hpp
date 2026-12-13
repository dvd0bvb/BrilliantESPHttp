/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

/**
 * @file BufferEndpointHandler.hpp
 * @brief Internal endpoint handlers for buffer-backed content.
 */

#pragma once

#include <cstddef>
#include <span>
#include <system_error>
#include <vector>

#include "BrilliantESPHttp/server/ServeStatic.hpp"
#include "StreamEndpointHandler.hpp"
#include "esp_err.h"
#include "esp_http_server.h"

namespace brilliant::ESPHttp {

  /**
   * @brief Endpoint handler serving bytes from a non-owning buffer view.
   *
   * The buffer storage must remain alive while this handler can serve requests.
   */
  class BufferEndpointHandler : public StreamEndpointHandler {
  public:
    /**
     * @brief Creates a handler referring to a byte buffer.
     * @param buffer Non-owning byte view to serve.
     * @param options Response content type and encoding.
     */
    BufferEndpointHandler(std::span<const std::byte> buffer,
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
     * @brief Serves the stored buffer in response to a request.
     * @param req HTTP request to handle.
     * @return An ESP-IDF result from sending the response.
     */
    static auto handleRequest(httpd_req_t* req) -> esp_err_t;

  private:
    /** @brief Non-owning view of the bytes served by this handler. */
    std::span<const std::byte> _buffer;
  };

  /**
   * @brief Buffer endpoint handler that owns the supplied byte storage.
   */
  class OwningBufferEndpointHandler : public BufferEndpointHandler {
  public:
    /**
     * @brief Takes ownership of a byte buffer and creates its endpoint handler.
     * @param buffer Bytes to own and serve.
     * @param options Response content type and encoding.
     */
    OwningBufferEndpointHandler(std::vector<std::byte> buffer,
                                StaticContentOptions options);

  private:
    /** @brief Storage backing the base handler's buffer view. */
    std::vector<std::byte> _ownedBuffer;
  };

}  // namespace brilliant::ESPHttp
