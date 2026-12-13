/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "BrilliantESPHttp/server/Server.hpp"
#include "HttpTestUtils.hpp"
#include "esp_http_server.h"
#include "unity.h"

namespace {

  struct MoveTrackingHandler {
    bool movedFrom{false};

    MoveTrackingHandler() = default;
    MoveTrackingHandler(const MoveTrackingHandler&) = default;

    MoveTrackingHandler(MoveTrackingHandler&& other) noexcept
        : movedFrom(false) {
      other.movedFrom = true;
    }

    auto operator()(httpd_req_t*) -> esp_err_t { return ESP_OK; }
  };

}  // namespace

TEST_CASE("Server copies lvalue callbacks", "[server]") {
  brilliant::ESPHttp::Server server;
  {
    const auto ec = server.start();
    TEST_ASSERT_FALSE_MESSAGE(ec, ec.message().c_str());
  }
  MoveTrackingHandler handler;
  TEST_ASSERT_FALSE(server.get("/lvalue", handler));
  TEST_ASSERT_FALSE(handler.movedFrom);

  TEST_ASSERT_FALSE(server.removeEndpoint("/lvalue", HTTP_GET));
  TEST_ASSERT_FALSE(server.stop());
}

TEST_CASE("HTTP server errors convert to error_code", "[server]") {
  const std::error_code error =
      brilliant::ESPHttp::HttpServerErrc{ESP_FAIL};

  TEST_ASSERT_EQUAL(static_cast<int>(ESP_FAIL), error.value());
  TEST_ASSERT_EQUAL_STRING("HttpServerError", error.category().name());
}

TEST_CASE("Server preserves endpoints across moves", "[server]") {
  brilliant::ESPHttp::Server source;
  TEST_ASSERT_FALSE(source.start());

  const std::string pathStorage = "prefix/moved/route/suffix";
  const auto path = std::string_view{pathStorage}.substr(6, 12);
  TEST_ASSERT_FALSE(source.get(path, [](httpd_req_t*) -> esp_err_t {
    return ESP_OK;
  }));

  brilliant::ESPHttp::Server moved(std::move(source));
  brilliant::ESPHttp::Server assigned;
  assigned = std::move(moved);

  const auto duplicate = assigned.get(path, [](httpd_req_t*) -> esp_err_t {
    return ESP_OK;
  });
  TEST_ASSERT_TRUE(duplicate.value() == ESP_ERR_HTTPD_HANDLER_EXISTS);

  TEST_ASSERT_FALSE(assigned.removeEndpoint(path, HTTP_GET));
  TEST_ASSERT_FALSE(assigned.stop());
}

TEST_CASE("Server distinguishes endpoints by HTTP method", "[server]") {
  brilliant::ESPHttp::Server server;
  {
    const auto ec = server.start();
    TEST_ASSERT_FALSE_MESSAGE(ec, ec.message().c_str());
  }
  const std::string pathStorage = "prefix/method/suffix";
  const auto path = std::string_view{pathStorage}.substr(6, 7);
  TEST_ASSERT_FALSE(server.get(path, [](httpd_req_t* request) {
    return httpd_resp_send(request, "GET", HTTPD_RESP_USE_STRLEN);
  }));
  TEST_ASSERT_FALSE(server.post(path, [](httpd_req_t* request) {
    return httpd_resp_send(request, "POST", HTTPD_RESP_USE_STRLEN);
  }));

  const auto duplicate = server.get(path, [](httpd_req_t*) {
    return ESP_OK;
  });
  TEST_ASSERT_TRUE(duplicate.value() == ESP_ERR_HTTPD_HANDLER_EXISTS);

  handler_test::Response response;
  TEST_ASSERT_EQUAL(ESP_OK, handler_test::requestGet(path, response));
  TEST_ASSERT_EQUAL_STRING("GET", response.body.c_str());

  response = {};
  TEST_ASSERT_EQUAL(ESP_OK, handler_test::requestPost(path, response));
  TEST_ASSERT_EQUAL_STRING("POST", response.body.c_str());

  TEST_ASSERT_FALSE(server.removeEndpoint(path, HTTP_POST));
  response = {};
  TEST_ASSERT_EQUAL(ESP_OK, handler_test::requestGet(path, response));
  TEST_ASSERT_EQUAL_STRING("GET", response.body.c_str());

  TEST_ASSERT_FALSE(server.removeEndpoint(path, HTTP_GET));
  TEST_ASSERT_FALSE(server.stop());
}

TEST_CASE("Server supports lifecycle and bulk endpoint removal",
          "[server][lifecycle]") {
  brilliant::ESPHttp::Server server;
  {
    const auto ec = server.start();
    TEST_ASSERT_FALSE_MESSAGE(ec, ec.message().c_str());
  }
  TEST_ASSERT_TRUE(server.start() ==
                   std::make_error_code(std::errc::already_connected));

  auto handler = [](httpd_req_t*) { return ESP_OK; };
  TEST_ASSERT_FALSE(server.get("/bulk-a", handler));
  TEST_ASSERT_FALSE(server.get("/bulk-b", handler));
  TEST_ASSERT_FALSE(server.removeAllEndpoints());

  TEST_ASSERT_FALSE(server.get("/bulk-a", handler));
  TEST_ASSERT_FALSE(server.stop());

  TEST_ASSERT_FALSE(server.start());
  TEST_ASSERT_FALSE(server.get("/bulk-a", handler));
  TEST_ASSERT_FALSE(server.stop());
}
