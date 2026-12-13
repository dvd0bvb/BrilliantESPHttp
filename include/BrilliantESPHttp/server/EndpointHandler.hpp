/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

/**
 * @file EndpointHandler.hpp
 * @brief Base and generic HTTP endpoint handler interfaces.
 */

#pragma once

#include <system_error>
#include <utility>

#include "BrilliantESPHttp/server/HttpServerError.hpp"
#include "esp_http_server.h"

namespace brilliant::ESPHttp {

  /**
   * @brief Interface for an endpoint handler registered with an HTTP server.
   */
  class EndpointHandler {
  public:
    /** @brief Destroys the endpoint handler. */
    virtual ~EndpointHandler() = default;

    /**
     * @brief Configures and registers this endpoint with the HTTP server.
     * @param handle ESP-IDF server handle.
     * @param uri URI configuration to populate and register.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    virtual auto registerMyself(httpd_handle_t handle,
                                httpd_uri_t& uri) -> std::error_code = 0;
  };

  /**
   * @brief Adapts a callable request handler to the endpoint interface.
   * @tparam F Callable accepting an HTTP request and returning an ESP-IDF
   * error.
   */
  template <class F>
  class GenericEndpointHandler : public EndpointHandler {
  public:
    /**
     * @brief Stores the callable used to handle requests.
     * @param f Callable to store.
     */
    GenericEndpointHandler(F f) : _f(std::move(f)) {}

    /**
     * @brief Registers the callable as the URI request callback.
     * @param handle ESP-IDF server handle.
     * @param uri URI configuration to populate and register.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    auto registerMyself(httpd_handle_t handle,
                        httpd_uri_t& uri) -> std::error_code override {
      uri.user_ctx = this;
      uri.handler = &GenericEndpointHandler<F>::handleRequest;
      return make_error_code({httpd_register_uri_handler(handle, &uri)});
    }

    /**
     * @brief Dispatches an ESP-IDF request to the stored callable.
     * @param req Request received by the HTTP server.
     * @return The callable's ESP-IDF result.
     */
    static auto handleRequest(httpd_req_t* req) {
      auto self = static_cast<GenericEndpointHandler<F>*>(req->user_ctx);
      return self->_f(req);
    }

  private:
    /** @brief Callable invoked for each request. */
    F _f;
  };

}  // namespace brilliant::ESPHttp
