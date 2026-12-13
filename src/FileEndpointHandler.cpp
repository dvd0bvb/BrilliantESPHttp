/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include "FileEndpointHandler.hpp"

#include <fstream>

#include "BrilliantESPHttp/server/HttpServerError.hpp"
#include "BrilliantESPHttp/server/ServeStatic.hpp"
#include "esp_err.h"

namespace brilliant::ESPHttp {

  FileEndpointHandler::FileEndpointHandler(const std::filesystem::path& path,
                                           StaticContentOptions options)
      : StreamEndpointHandler(std::move(options)), _path(path) {}

  auto FileEndpointHandler::registerMyself(httpd_handle_t server,
                                           httpd_uri_t& uriConfig)
      -> std::error_code {
    uriConfig.user_ctx = this;
    uriConfig.handler = &FileEndpointHandler::handleRequest;
    return make_error_code({httpd_register_uri_handler(server, &uriConfig)});
  }

  auto FileEndpointHandler::handleRequest(httpd_req_t* req) -> esp_err_t {
    auto self = static_cast<FileEndpointHandler*>(req->user_ctx);
    std::ifstream stream(self->_path);
    return self->handle(req, stream);
  }

}  // namespace brilliant::ESPHttp