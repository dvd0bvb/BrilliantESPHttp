/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

/**
 * @file Server.hpp
 * @brief HTTP server and endpoint registration interface.
 */

#pragma once

#include <concepts>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

#include "BrilliantESPHttp/server/EndpointHandler.hpp"
#include "esp_http_server.h"
#include "sdkconfig.h"

namespace brilliant::ESPHttp {

  /**
   * @brief Callable accepting an HTTP request and returning an ESP-IDF result.
   * @tparam F Callable type.
   */
  template <class F>
  concept RequestHandler =
      std::invocable<F, httpd_req_t*> &&
      std::same_as<std::invoke_result_t<F, httpd_req_t*>, esp_err_t>;

  /**
   * @brief Owns an ESP-IDF HTTP server and its registered endpoint handlers.
   */
  class Server {
  public:
    /** @brief Creates a server wrapper without starting the HTTP server. */
    Server() = default;

    /** @brief Stops the server and releases its registered handlers. */
    ~Server();

    /** @brief Copying server ownership is not supported. */
    Server(const Server&) = delete;

    /** @brief Copy assignment is not supported. */
    auto operator=(const Server&) -> Server& = delete;

    /**
     * @brief Transfers the running server and its endpoint handlers.
     * @param other Server to move from.
     */
    Server(Server&& other);

    /**
     * @brief Stops the current server and takes ownership from another server.
     * @param other Server to move from.
     * @return A reference to this server.
     */
    auto operator=(Server&& other) -> Server&;

    /**
     * @brief Gets the underlying ESP-IDF server handle.
     * @return The server handle, or nullptr if the server is stopped.
     */
    auto handle() const -> httpd_handle_t;

    /**
     * @brief Starts the HTTP server with the given configuration
     * 
     * @param config The configuration object
     * @return An empty error code on success, or an ESP-IDF error.
     */
    auto start(httpd_config_t& config) -> std::error_code;

    /**
     * @brief Starts the HTTP server with the ESP-IDF default configuration.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    auto start() -> std::error_code;

    /**
     * @brief Stops the HTTP server and releases all registered handlers.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    auto stop() -> std::error_code;

    /**
     * @brief Registers a GET endpoint.
     * @param path URI path for the endpoint.
     * @param handler Endpoint handler to register; ownership is consumed.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    auto get(std::string_view path,
             std::unique_ptr<EndpointHandler> handler) -> std::error_code;

    /**
     * @brief Registers a GET endpoint using a callable request handler.
     * @tparam F Callable satisfying RequestHandler.
     * @param path URI path for the endpoint.
     * @param f Callable invoked for each request.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    template <RequestHandler F>
    auto get(std::string_view path, F&& f) {
      return get(path,
                 std::make_unique<GenericEndpointHandler<std::decay_t<F>>>(
                     std::forward<F>(f)));
    }

    /**
     * @brief Registers a POST endpoint.
     * @param path URI path for the endpoint.
     * @param handler Endpoint handler to register; ownership is consumed.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    auto post(std::string_view path,
              std::unique_ptr<EndpointHandler> handler) -> std::error_code;

    /**
     * @brief Registers a POST endpoint using a callable request handler.
     * @tparam F Callable satisfying RequestHandler.
     * @param path URI path for the endpoint.
     * @param f Callable invoked for each request.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    template <RequestHandler F>
    auto post(std::string_view path, F&& f) {
      return post(path,
                  std::make_unique<GenericEndpointHandler<std::decay_t<F>>>(
                      std::forward<F>(f)));
    }

#if CONFIG_HTTPD_WS_SUPPORT
    /**
     * @brief Registers a WebSocket endpoint.
     * @note Available only when CONFIG_HTTPD_WS_SUPPORT is enabled.
     * @param path URI path for the endpoint.
     * @param handler Endpoint handler to register; ownership is consumed.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    auto addWs(std::string_view path,
               std::unique_ptr<EndpointHandler> handler) -> std::error_code;

    /**
     * @brief Registers a WebSocket endpoint using a callable request handler.
     * @tparam F Callable satisfying RequestHandler.
     * @param path URI path for the endpoint.
     * @param f Callable invoked for the handshake and WebSocket frames.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    template <RequestHandler F>
    auto addWs(std::string_view path, F&& f) {
      return addWs(path,
                   std::make_unique<GenericEndpointHandler<std::decay_t<F>>>(
                       std::forward<F>(f)));
    }

    /**
     * @brief Unregisters a WebSocket endpoint.
     * @param path URI path of the endpoint.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    auto removeWs(std::string_view path) -> std::error_code;
#endif

    /**
     * @brief Unregisters an endpoint for the specified HTTP method.
     * @param path URI path of the endpoint.
     * @param method HTTP method used when the endpoint was registered.
     * @return An empty error code if removed or not found, or an ESP-IDF error.
     */
    auto removeEndpoint(std::string_view path,
                        httpd_method_t method) -> std::error_code;

    /**
     * @brief Unregisters all endpoints currently owned by this server.
     * @return An empty error code on success, or the first ESP-IDF error.
     */
    auto removeAllEndpoints() -> std::error_code;

  private:
    /**
     * @brief Registers a handler using the supplied method and WebSocket mode.
     * @param path URI path for the endpoint.
     * @param method HTTP method for the endpoint.
     * @param isWs Whether the endpoint performs a WebSocket upgrade.
     * @param handler Handler to register; ownership is consumed by this call.
     * @return An empty error code on success, or an ESP-IDF error.
     */
    auto addHandler(std::string_view path, httpd_method_t method, bool isWs,
                    std::unique_ptr<EndpointHandler> handler)
        -> std::error_code;
    
    httpd_handle_t _handle{nullptr};
      
    struct HandlerEntry {
      std::string path;
      httpd_method_t method;
      std::unique_ptr<EndpointHandler> handler;
    };

    std::vector<HandlerEntry> _handlers;
  };

}  // namespace brilliant::ESPHttp
