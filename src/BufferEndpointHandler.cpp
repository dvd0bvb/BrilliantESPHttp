/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include "BufferEndpointHandler.hpp"

#include <spanstream>

#include "BrilliantESPHttp/server/HttpServerError.hpp"
#include "BrilliantESPHttp/server/ServeStatic.hpp"
#include "StreamEndpointHandler.hpp"
#include "esp_err.h"

namespace brilliant::ESPHttp {

  BufferEndpointHandler::BufferEndpointHandler(
      std::span<const std::byte> buffer, StaticContentOptions options)
      : StreamEndpointHandler(std::move(options)), _buffer(buffer) {}

  auto BufferEndpointHandler::registerMyself(httpd_handle_t server,
                                             httpd_uri_t& uriConfig)
      -> std::error_code {
    uriConfig.user_ctx = this;
    uriConfig.handler = &BufferEndpointHandler::handleRequest;
    return make_error_code({httpd_register_uri_handler(server, &uriConfig)});
  }

  auto BufferEndpointHandler::handleRequest(httpd_req_t* req) -> esp_err_t {
    auto self = static_cast<BufferEndpointHandler*>(req->user_ctx);
    std::span span(reinterpret_cast<const char*>(self->_buffer.data()),
                   self->_buffer.size());
    std::ispanstream stream(span);
    return self->handle(req, stream);
  }

  OwningBufferEndpointHandler::OwningBufferEndpointHandler(
      std::vector<std::byte> buffer, StaticContentOptions options)
      : BufferEndpointHandler(
            std::span<const std::byte>(buffer.data(), buffer.size()),
            std::move(options)),
        _ownedBuffer(std::move(buffer)) {}

}  // namespace brilliant::ESPHttp
