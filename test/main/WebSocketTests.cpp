/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "BrilliantESPHttp/server/Server.hpp"
#include "esp_websocket_client.h"
#include "freertos/event_groups.h"
#include "unity.h"

namespace {

  constexpr EventBits_t kConnected = BIT0;
  constexpr EventBits_t kMessageReceived = BIT1;
  constexpr EventBits_t kClientError = BIT2;
  constexpr EventBits_t kDisconnected = BIT3;
  constexpr std::size_t kMaxPayloadSize = 64;
  constexpr TickType_t kEventTimeout = pdMS_TO_TICKS(5000);

  class EventGroup {
  public:
    EventGroup() : _handle(xEventGroupCreate()) {}

    ~EventGroup() {
      if (_handle != nullptr) {
        vEventGroupDelete(_handle);
      }
    }

    EventGroup(const EventGroup&) = delete;
    auto operator=(const EventGroup&) -> EventGroup& = delete;

    auto get() const -> EventGroupHandle_t { return _handle; }

  private:
    EventGroupHandle_t _handle;
  };

  class WebSocketClient {
  public:
    explicit WebSocketClient(esp_websocket_client_handle_t handle)
        : _handle(handle) {}

    ~WebSocketClient() {
      if (_handle != nullptr) {
        if (_started) {
          (void)esp_websocket_client_stop(_handle);
        }
        (void)esp_websocket_client_destroy(_handle);
      }
    }

    WebSocketClient(const WebSocketClient&) = delete;
    auto operator=(const WebSocketClient&) -> WebSocketClient& = delete;

    auto get() const -> esp_websocket_client_handle_t { return _handle; }

    auto start() -> esp_err_t {
      const auto result = esp_websocket_client_start(_handle);
      _started = result == ESP_OK;
      return result;
    }

    auto stop() -> esp_err_t {
      if (!_started) {
        return ESP_OK;
      }
      const auto result = esp_websocket_client_stop(_handle);
      if (result == ESP_OK) {
        _started = false;
      }
      return result;
    }

  private:
    esp_websocket_client_handle_t _handle;
    bool _started{false};
  };

  struct ClientState {
    EventGroupHandle_t events;
    std::array<std::uint8_t, kMaxPayloadSize> payload{};
    std::size_t payloadLength{0};
    std::uint8_t opcode{0};
  };

  auto echoWebSocketFrame(httpd_req_t* request) -> esp_err_t {
    if (request->method == HTTP_GET) {
      return ESP_OK;
    }

    httpd_ws_frame_t frame{};
    if (const auto result = httpd_ws_recv_frame(request, &frame, 0);
        result != ESP_OK) {
      return result;
    }

    std::array<std::uint8_t, kMaxPayloadSize> payload{};
    if (frame.len > payload.size()) {
      return ESP_ERR_INVALID_SIZE;
    }
    frame.payload = payload.data();

    if (frame.len > 0) {
      if (const auto result = httpd_ws_recv_frame(request, &frame, frame.len);
          result != ESP_OK) {
        return result;
      }
    }

    return httpd_ws_send_frame(request, &frame);
  }

  void websocketEventHandler(void* argument, esp_event_base_t, std::int32_t id,
                             void* eventData) {
    auto& state = *static_cast<ClientState*>(argument);
    if (id == WEBSOCKET_EVENT_CONNECTED) {
      xEventGroupSetBits(state.events, kConnected);
    } else if (id == WEBSOCKET_EVENT_DISCONNECTED) {
      xEventGroupSetBits(state.events, kDisconnected);
    } else if (id == WEBSOCKET_EVENT_ERROR) {
      xEventGroupSetBits(state.events, kClientError);
    } else if (id == WEBSOCKET_EVENT_DATA) {
      const auto& data =
          *static_cast<const esp_websocket_event_data_t*>(eventData);
      if (data.payload_offset == 0) {
        state.payloadLength = 0;
        state.opcode = data.op_code;
      }

      if (data.payload_offset < 0 || data.data_len < 0 ||
          data.payload_len < 0) {
        xEventGroupSetBits(state.events, kClientError);
        return;
      }

      const auto offset = static_cast<std::size_t>(data.payload_offset);
      const auto length = static_cast<std::size_t>(data.data_len);
      const auto payloadLength = static_cast<std::size_t>(data.payload_len);
      if (payloadLength > state.payload.size() || offset > payloadLength ||
          length > payloadLength - offset ||
          (length > 0 && data.data_ptr == nullptr)) {
        xEventGroupSetBits(state.events, kClientError);
        return;
      }

      if (length > 0) {
        std::copy_n(reinterpret_cast<const std::uint8_t*>(data.data_ptr),
                    length, state.payload.begin() + offset);
      }
      state.payloadLength = offset + length;

      if (state.payloadLength == payloadLength) {
        xEventGroupSetBits(state.events, kMessageReceived);
      }
    }
  }

  auto waitForEvent(EventGroupHandle_t events, EventBits_t bit) -> EventBits_t {
    return xEventGroupWaitBits(events, bit | kClientError, pdFALSE, pdFALSE,
                               kEventTimeout);
  }

}  // namespace

TEST_CASE("Server handles WebSocket text and binary frames",
          "[server][websocket]") {
  brilliant::ESPHttp::Server server;
  TEST_ASSERT_FALSE(server.start());
  TEST_ASSERT_FALSE(server.addWs("/echo", &echoWebSocketFrame));

  EventGroup events;
  TEST_ASSERT_NOT_NULL(events.get());
  ClientState state{.events = events.get()};

  esp_websocket_client_config_t config{};
  config.uri = "ws://127.0.0.1:80/echo";
  config.disable_auto_reconnect = true;
  config.network_timeout_ms = 5000;
  auto handle = esp_websocket_client_init(&config);
  TEST_ASSERT_NOT_NULL(handle);
  WebSocketClient client(handle);

  TEST_ASSERT_EQUAL(
      ESP_OK, esp_websocket_register_events(client.get(), WEBSOCKET_EVENT_ANY,
                                            &websocketEventHandler, &state));
  TEST_ASSERT_EQUAL(ESP_OK, client.start());

  auto eventBits = waitForEvent(events.get(), kConnected);
  TEST_ASSERT_TRUE((eventBits & kConnected) != 0);
  TEST_ASSERT_FALSE((eventBits & kClientError) != 0);

  constexpr std::string_view textPayload{"websocket text"};
  TEST_ASSERT_EQUAL(static_cast<int>(textPayload.size()),
                    esp_websocket_client_send_text(
                        client.get(), textPayload.data(),
                        static_cast<int>(textPayload.size()), kEventTimeout));

  eventBits = waitForEvent(events.get(), kMessageReceived);
  TEST_ASSERT_TRUE((eventBits & kMessageReceived) != 0);
  TEST_ASSERT_FALSE((eventBits & kClientError) != 0);
  TEST_ASSERT_EQUAL(HTTPD_WS_TYPE_TEXT, state.opcode);
  TEST_ASSERT_EQUAL(textPayload.size(), state.payloadLength);
  TEST_ASSERT_EQUAL_MEMORY(textPayload.data(), state.payload.data(),
                           textPayload.size());

  constexpr std::array<std::uint8_t, 5> binaryPayload{0x00, 0x01, 0x7f, 0x80,
                                                      0xff};
  xEventGroupClearBits(events.get(), kMessageReceived | kClientError);
  TEST_ASSERT_EQUAL(
      static_cast<int>(binaryPayload.size()),
      esp_websocket_client_send_bin(
          client.get(), reinterpret_cast<const char*>(binaryPayload.data()),
          static_cast<int>(binaryPayload.size()), kEventTimeout));

  eventBits = waitForEvent(events.get(), kMessageReceived);
  TEST_ASSERT_TRUE((eventBits & kMessageReceived) != 0);
  TEST_ASSERT_FALSE((eventBits & kClientError) != 0);
  TEST_ASSERT_EQUAL(HTTPD_WS_TYPE_BINARY, state.opcode);
  TEST_ASSERT_EQUAL(binaryPayload.size(), state.payloadLength);
  TEST_ASSERT_EQUAL_MEMORY(binaryPayload.data(), state.payload.data(),
                           binaryPayload.size());

  TEST_ASSERT_EQUAL(ESP_OK, client.stop());
  TEST_ASSERT_FALSE(server.removeWs("/echo"));
}
