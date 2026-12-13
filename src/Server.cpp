/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include "BrilliantESPHttp/server/Server.hpp"

#include <algorithm>
#include <memory>
#include <system_error>
#include <utility>

#include "BrilliantESPHttp/server/EndpointHandler.hpp"
#include "BrilliantESPHttp/server/HttpServerError.hpp"
#include "esp_http_server.h"

namespace brilliant::ESPHttp {

  Server::~Server() { auto _ = stop(); }

  Server::Server(Server&& other)
      : _handle(std::exchange(other._handle, nullptr)),
        _handlers(std::move(other._handlers)) {}

  auto Server::operator=(Server&& other) -> Server& {
    auto _ = stop();
    _handle = std::exchange(other._handle, nullptr);
    _handlers = std::move(other._handlers);
    return *this;
  }

  auto Server::handle() const -> httpd_handle_t { return _handle; }

  auto Server::start(httpd_config_t& config) -> std::error_code {
    if (_handle) {
      return std::make_error_code(std::errc::already_connected);
    }

    _handlers.reserve(config.max_uri_handlers);
    const auto ret = httpd_start(&_handle, &config);
    if (ret != ESP_OK) {
      _handle = nullptr;
    }
    return make_error_code({ret});
  }

  auto Server::start() -> std::error_code {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    return start(config);
  }

  auto Server::stop() -> std::error_code {
    if (_handle) {
      const auto ret = httpd_stop(_handle);
      if (ret == ESP_OK) {  // extremely unlikely
        _handle = nullptr;
        _handlers.clear();
      }
      return make_error_code({ret});
    }
    return std::error_code{};
  }

  auto Server::get(std::string_view path,
                   std::unique_ptr<EndpointHandler> handler)
      -> std::error_code {
    return addHandler(path, HTTP_GET, false, std::move(handler));
  }

  auto Server::post(std::string_view path,
                    std::unique_ptr<EndpointHandler> handler)
      -> std::error_code {
    return addHandler(path, HTTP_POST, false, std::move(handler));
  }

#ifdef CONFIG_HTTPD_WS_SUPPORT
  auto Server::addWs(std::string_view path,
                     std::unique_ptr<EndpointHandler> handler)
      -> std::error_code {
    return addHandler(path, HTTP_GET, true, std::move(handler));
  }

  auto Server::removeWs(std::string_view path) -> std::error_code {
    return removeEndpoint(path, HTTP_GET);
  }
#endif

  auto Server::removeEndpoint(std::string_view path, httpd_method_t method)
      -> std::error_code {
    auto found = std::find_if(
        _handlers.begin(), _handlers.end(), [path, method](auto& entry) {
          return entry.path == path && entry.method == method;
        });
    if (/*auto found = _handlers.find(
            std::pair<std::string_view, httpd_method_t>{path, method});*/
        found != _handlers.end()) {
      const auto ret =
          httpd_unregister_uri_handler(_handle, found->path.c_str(), method);
      if (ret == ESP_OK) {
        _handlers.erase(found);
      }
      return make_error_code({ret});
    }
    return {};
  }

  auto Server::removeAllEndpoints() -> std::error_code {
    if (!_handle) {
      _handlers.clear();
      return {};
    }

    for (auto it = _handlers.begin(); it != _handlers.end();) {
      // auto [path, method] = it->first;
      const auto ret =
          httpd_unregister_uri_handler(_handle, it->path.data(), it->method);
      if (ret == ESP_OK) {
        it = _handlers.erase(it);
      } else {
        return make_error_code({ret});
      }
    }
    return {};
  }

  auto Server::addHandler(std::string_view path, httpd_method_t method,
                          bool isWs, std::unique_ptr<EndpointHandler> handler)
      -> std::error_code {
    if (!handler) {
      return std::make_error_code(std::errc::invalid_argument);
    }

    // httpd checks if a handler for a given path/method pair exists
    // no need to add an extra check here
    std::string ownedPath(path.data(), path.length());
    httpd_uri_t uriConfig{.uri = ownedPath.data(),
                          .method = method,
                          .handler = nullptr,
                          .user_ctx = nullptr,
#if CONFIG_HTTPD_WS_SUPPORT
                          .is_websocket = isWs,
                          .handle_ws_control_frames = false,
                          .supported_subprotocol = nullptr
#endif
    };
    if (const auto ec = handler->registerMyself(_handle, uriConfig)) {
      return ec;
    }
    _handlers.emplace_back(HandlerEntry{.path = std::move(ownedPath),
                                        .method = method,
                                        .handler = std::move(handler)});
    return {};
  }
}  // namespace brilliant::ESPHttp