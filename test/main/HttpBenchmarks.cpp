/*
 * SPDX-FileCopyrightText: 2026 David Brill
 * SPDX-License-Identifier: MIT
 */

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "BrilliantESPHttp/server/Server.hpp"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "unity.h"

namespace {

  constexpr std::array<std::size_t, 3> kHandlerCounts{1, 4, 8};
  constexpr std::size_t kMaxHandlers = 8;
  constexpr std::size_t kWarmupRuns = 2;
  constexpr std::size_t kMeasuredRuns = 5;
  constexpr std::size_t kRequestsPerRun = 20;
  constexpr std::size_t kWarmupRequests = 2;
  constexpr int kRequestTimeoutMs = 2000;
  constexpr char kLogTag[] = "http-benchmark";
  constexpr char kRequestPath[] = "/benchmark";
  constexpr char kRequestUrl[] = "http://127.0.0.1:80/benchmark";
  // ESP-IDF creates its HTTP server task with this name in httpd_start().
  constexpr char kHttpServerTaskName[] = "httpd";

  struct HeapSnapshot {
    std::size_t free8Bit{};
    std::size_t freeInternal{};
    std::size_t largestInternalBlock{};
  };

  struct HeapDelta {
    std::int64_t free8Bit{};
    std::int64_t freeInternal{};
    std::int64_t largestInternalBlock{};
  };

  struct TimingSummary {
    std::int64_t medianUs{};
    std::int64_t minUs{};
    std::int64_t maxUs{};
  };

  struct RegistrationRun {
    std::int64_t registrationUs{};
    std::int64_t removalUs{};
    HeapDelta serverStartHeap;
    HeapDelta endpointHeap;
    HeapDelta removalHeap;
  };

  struct StackSample {
    UBaseType_t freeBefore{};
    UBaseType_t freeAfter{};
    std::size_t stackSizeBytes{};
  };

  struct ClientEvents {
    std::size_t connectionCount{};
  };

  class RawServer {
  public:
    ~RawServer() {
      if (_handle != nullptr) {
        (void)httpd_stop(_handle);
      }
    }

    auto start(httpd_config_t& config) -> bool {
      return httpd_start(&_handle, &config) == ESP_OK;
    }

    auto start() -> bool {
      httpd_config_t config = HTTPD_DEFAULT_CONFIG();
      return start(config);
    }

    auto handle() const -> httpd_handle_t { return _handle; }

  private:
    httpd_handle_t _handle{nullptr};
  };

  class HttpClient {
  public:
    explicit HttpClient(esp_http_client_handle_t handle) : _handle(handle) {}

    ~HttpClient() {
      if (_handle != nullptr) {
        esp_http_client_cleanup(_handle);
      }
    }

    HttpClient(const HttpClient&) = delete;
    auto operator=(const HttpClient&) -> HttpClient& = delete;

    auto get() const -> esp_http_client_handle_t { return _handle; }

  private:
    esp_http_client_handle_t _handle;
  };

  auto heapSnapshot() -> HeapSnapshot {
    return {heap_caps_get_free_size(MALLOC_CAP_8BIT),
            heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
            heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)};
  }

  auto heapDelta(const HeapSnapshot& before,
                 const HeapSnapshot& after) -> HeapDelta {
    return {static_cast<std::int64_t>(before.free8Bit) -
                static_cast<std::int64_t>(after.free8Bit),
            static_cast<std::int64_t>(before.freeInternal) -
                static_cast<std::int64_t>(after.freeInternal),
            static_cast<std::int64_t>(before.largestInternalBlock) -
                static_cast<std::int64_t>(after.largestInternalBlock)};
  }

  auto additionalStackBytes(const StackSample& sample) -> std::uint32_t {
    return sample.freeBefore > sample.freeAfter
               ? sample.freeBefore - sample.freeAfter
               : 0;
  }

  auto summarize(std::array<std::int64_t, kMeasuredRuns> values)
      -> TimingSummary {
    std::sort(values.begin(), values.end());
    return {values[kMeasuredRuns / 2], values.front(), values.back()};
  }

  auto sendBenchmarkResponse(httpd_req_t* request) -> esp_err_t {
    return httpd_resp_send(request, "ok", 2);
  }

  auto makePaths() -> std::array<std::array<char, 16>, kMaxHandlers> {
    std::array<std::array<char, 16>, kMaxHandlers> paths{};
    for (std::size_t i = 0; i < paths.size(); ++i) {
      std::snprintf(paths[i].data(), paths[i].size(), "/bench%u",
                    static_cast<unsigned>(i));
    }
    return paths;
  }

  auto measureRawRegistration(std::size_t handlerCount,
                              RegistrationRun& result) -> bool {
    RawServer server;
    const auto paths = makePaths();
    std::array<httpd_uri_t, kMaxHandlers> uriConfigs{};
    for (std::size_t i = 0; i < handlerCount; ++i) {
      uriConfigs[i].uri = paths[i].data();
      uriConfigs[i].method = HTTP_GET;
      uriConfigs[i].handler = &sendBenchmarkResponse;
    }

    const auto beforeStart = heapSnapshot();
    if (!server.start()) {
      return false;
    }

    const auto afterStart = heapSnapshot();
    result.serverStartHeap = heapDelta(beforeStart, afterStart);
    const auto beforeRegistration = afterStart;

    const auto registrationStart = esp_timer_get_time();
    std::size_t registered = 0;
    for (; registered < handlerCount; ++registered) {
      if (httpd_register_uri_handler(server.handle(),
                                     &uriConfigs[registered]) != ESP_OK) {
        return false;
      }
    }
    result.registrationUs = esp_timer_get_time() - registrationStart;
    const auto afterRegistration = heapSnapshot();
    result.endpointHeap = heapDelta(beforeRegistration, afterRegistration);

    const auto removalStart = esp_timer_get_time();
    for (std::size_t i = 0; i < registered; ++i) {
      if (httpd_unregister_uri_handler(server.handle(), paths[i].data(),
                                       HTTP_GET) != ESP_OK) {
        return false;
      }
    }
    result.removalUs = esp_timer_get_time() - removalStart;
    result.removalHeap = heapDelta(afterRegistration, heapSnapshot());
    return true;
  }

  auto measureWrappedRegistration(std::size_t handlerCount,
                                  RegistrationRun& result) -> bool {
    brilliant::ESPHttp::Server server;
    const auto paths = makePaths();
    const auto beforeStart = heapSnapshot();
    if (server.start()) {
      return false;
    }

    const auto afterStart = heapSnapshot();
    result.serverStartHeap = heapDelta(beforeStart, afterStart);
    const auto beforeRegistration = afterStart;

    const auto registrationStart = esp_timer_get_time();
    for (std::size_t i = 0; i < handlerCount; ++i) {
      if (server.get(paths[i].data(), &sendBenchmarkResponse)) {
        return false;
      }
    }
    result.registrationUs = esp_timer_get_time() - registrationStart;
    const auto afterRegistration = heapSnapshot();
    result.endpointHeap = heapDelta(beforeRegistration, afterRegistration);

    const auto removalStart = esp_timer_get_time();
    if (server.removeAllEndpoints()) {
      return false;
    }
    result.removalUs = esp_timer_get_time() - removalStart;
    result.removalHeap = heapDelta(afterRegistration, heapSnapshot());
    return true;
  }

  auto medianHeapDelta(const std::array<RegistrationRun, kMeasuredRuns>& runs,
                       HeapDelta RegistrationRun::*member) -> HeapDelta {
    std::array<std::int64_t, kMeasuredRuns> free8Bit{};
    std::array<std::int64_t, kMeasuredRuns> freeInternal{};
    std::array<std::int64_t, kMeasuredRuns> largestInternalBlock{};
    for (std::size_t i = 0; i < runs.size(); ++i) {
      const auto& delta = runs[i].*member;
      free8Bit[i] = delta.free8Bit;
      freeInternal[i] = delta.freeInternal;
      largestInternalBlock[i] = delta.largestInternalBlock;
    }
    return {summarize(free8Bit).medianUs, summarize(freeInternal).medianUs,
            summarize(largestInternalBlock).medianUs};
  }

  auto logRegistrationResults(
      const char* implementation, std::size_t handlerCount,
      const std::array<RegistrationRun, kMeasuredRuns>& runs) -> void {
    std::array<std::int64_t, kMeasuredRuns> registrationTimes{};
    std::array<std::int64_t, kMeasuredRuns> removalTimes{};
    for (std::size_t i = 0; i < runs.size(); ++i) {
      registrationTimes[i] = runs[i].registrationUs;
      removalTimes[i] = runs[i].removalUs;
    }
    const auto registration = summarize(registrationTimes);
    const auto removal = summarize(removalTimes);
    const auto startHeap =
        medianHeapDelta(runs, &RegistrationRun::serverStartHeap);
    const auto endpointHeap =
        medianHeapDelta(runs, &RegistrationRun::endpointHeap);
    const auto removalHeap =
        medianHeapDelta(runs, &RegistrationRun::removalHeap);

    ESP_LOGI(kLogTag,
             "%s handlers=%u warmups=%u samples=%u "
             "register median/min/max=%lld/%lld/%lld us "
             "(%.2f us/handler), remove median/min/max=%lld/%lld/%lld us",
             implementation, static_cast<unsigned>(handlerCount),
             static_cast<unsigned>(kWarmupRuns),
             static_cast<unsigned>(kMeasuredRuns),
             static_cast<long long>(registration.medianUs),
             static_cast<long long>(registration.minUs),
             static_cast<long long>(registration.maxUs),
             static_cast<double>(registration.medianUs) / handlerCount,
             static_cast<long long>(removal.medianUs),
             static_cast<long long>(removal.minUs),
             static_cast<long long>(removal.maxUs));
    ESP_LOGI(kLogTag,
             "%s handlers=%u heap delta bytes "
             "server-start free8/internal/largest=%lld/%lld/%lld "
             "registered=%lld/%lld/%lld removed=%lld/%lld/%lld",
             implementation, static_cast<unsigned>(handlerCount),
             static_cast<long long>(startHeap.free8Bit),
             static_cast<long long>(startHeap.freeInternal),
             static_cast<long long>(startHeap.largestInternalBlock),
             static_cast<long long>(endpointHeap.free8Bit),
             static_cast<long long>(endpointHeap.freeInternal),
             static_cast<long long>(endpointHeap.largestInternalBlock),
             static_cast<long long>(removalHeap.free8Bit),
             static_cast<long long>(removalHeap.freeInternal),
             static_cast<long long>(removalHeap.largestInternalBlock));
  }

  auto runRegistrationBenchmarks() -> bool {
    for (const auto handlerCount : kHandlerCounts) {
      RegistrationRun ignored;
      for (std::size_t i = 0; i < kWarmupRuns; ++i) {
        if (!measureRawRegistration(handlerCount, ignored) ||
            !measureWrappedRegistration(handlerCount, ignored)) {
          return false;
        }
      }

      std::array<RegistrationRun, kMeasuredRuns> rawRuns{};
      std::array<RegistrationRun, kMeasuredRuns> wrappedRuns{};
      for (std::size_t i = 0; i < kMeasuredRuns; ++i) {
        if (!measureRawRegistration(handlerCount, rawRuns[i]) ||
            !measureWrappedRegistration(handlerCount, wrappedRuns[i])) {
          return false;
        }
      }
      logRegistrationResults("raw-idf", handlerCount, rawRuns);
      logRegistrationResults("wrapper", handlerCount, wrappedRuns);
    }
    return true;
  }

  auto measureServerTaskStack(bool useWrapper, std::size_t handlerCount,
                              StackSample& sample) -> bool;

  auto runStackBenchmarks() -> bool {
    for (const auto handlerCount : kHandlerCounts) {
      StackSample rawSample{};
      StackSample wrappedSample{};
      if (!measureServerTaskStack(false, handlerCount, rawSample) ||
          !measureServerTaskStack(true, handlerCount, wrappedSample)) {
        return false;
      }
      ESP_LOGI(
          kLogTag,
          "httpd task handlers=%u stack size=%u bytes; after %u "
          "warmup and %u measured requests, additional/total peak "
          "raw=%u/%u wrapper=%u/%u bytes",
          static_cast<unsigned>(handlerCount),
          static_cast<unsigned>(rawSample.stackSizeBytes),
          static_cast<unsigned>(kWarmupRuns),
          static_cast<unsigned>(kMeasuredRuns),
          static_cast<unsigned>(additionalStackBytes(rawSample)),
          static_cast<unsigned>(rawSample.stackSizeBytes - rawSample.freeAfter),
          static_cast<unsigned>(additionalStackBytes(wrappedSample)),
          static_cast<unsigned>(wrappedSample.stackSizeBytes -
                                wrappedSample.freeAfter));
    }
    return true;
  }

  auto countClientConnections(esp_http_client_event_t* event) -> esp_err_t {
    if (event->event_id == HTTP_EVENT_ON_CONNECTED) {
      auto* state = static_cast<ClientEvents*>(event->user_data);
      ++state->connectionCount;
    }
    return ESP_OK;
  }

  auto performRequestBatch(esp_http_client_handle_t client,
                           std::size_t requestCount,
                           std::int64_t& elapsedUs) -> bool {
    const auto start = esp_timer_get_time();
    for (std::size_t i = 0; i < requestCount; ++i) {
      const auto performResult = esp_http_client_perform(client);
      if (performResult != ESP_OK) {
        ESP_LOGE(kLogTag, "HTTP client perform failed: %s",
                 esp_err_to_name(performResult));
        return false;
      }
      if (esp_http_client_get_status_code(client) != 200) {
        ESP_LOGE(kLogTag, "Unexpected HTTP status: %d",
                 esp_http_client_get_status_code(client));
        return false;
      }
    }
    elapsedUs = esp_timer_get_time() - start;
    return true;
  }

  auto measureServerTaskStack(bool useWrapper, std::size_t handlerCount,
                              StackSample& sample) -> bool {
    httpd_config_t serverConfig = HTTPD_DEFAULT_CONFIG();
    RawServer rawServer;
    brilliant::ESPHttp::Server wrapperServer;
    if (useWrapper) {
      if (wrapperServer.start(serverConfig)) {
        return false;
      }
    } else if (!rawServer.start(serverConfig)) {
      return false;
    }

    const auto paths = makePaths();
    std::array<httpd_uri_t, kMaxHandlers> uriConfigs{};
    const auto serverHandle =
        useWrapper ? wrapperServer.handle() : rawServer.handle();
    for (std::size_t i = 0; i < handlerCount; ++i) {
      if (useWrapper) {
        if (wrapperServer.get(paths[i].data(), &sendBenchmarkResponse)) {
          ESP_LOGE(kLogTag, "Failed to register wrapper stack benchmark URI");
          return false;
        }
      } else {
        uriConfigs[i].uri = paths[i].data();
        uriConfigs[i].method = HTTP_GET;
        uriConfigs[i].handler = &sendBenchmarkResponse;
        if (httpd_register_uri_handler(serverHandle, &uriConfigs[i]) !=
            ESP_OK) {
          ESP_LOGE(kLogTag, "Failed to register raw stack benchmark URI");
          return false;
        }
      }
    }

    const auto serverTask = xTaskGetHandle(kHttpServerTaskName);
    if (serverTask == nullptr) {
      ESP_LOGE(kLogTag, "HTTP server task '%s' was not found",
               kHttpServerTaskName);
      return false;
    }
    vTaskDelay(1);
    const auto freeBefore = uxTaskGetStackHighWaterMark(serverTask);

    std::array<char, 48> requestUrl{};
    std::snprintf(requestUrl.data(), requestUrl.size(), "http://127.0.0.1:80%s",
                  paths[handlerCount - 1].data());
    ClientEvents clientEvents{};
    esp_http_client_config_t clientConfig{};
    clientConfig.url = requestUrl.data();
    clientConfig.timeout_ms = kRequestTimeoutMs;
    clientConfig.event_handler = &countClientConnections;
    clientConfig.user_data = &clientEvents;
    const auto handle = esp_http_client_init(&clientConfig);
    if (handle == nullptr) {
      ESP_LOGE(kLogTag, "Failed to initialize HTTP client for stack benchmark");
      return false;
    }
    HttpClient client(handle);
    if (const auto result = esp_http_client_set_header(
            client.get(), "Connection", "keep-alive");
        result != ESP_OK) {
      ESP_LOGE(kLogTag, "Failed to set stack benchmark keep-alive header: %s",
               esp_err_to_name(result));
      return false;
    }

    auto freeAfter = freeBefore;
    for (std::size_t i = 0; i < kWarmupRuns + kMeasuredRuns; ++i) {
      std::int64_t elapsedUs{};
      if (!performRequestBatch(client.get(), 1, elapsedUs)) {
        return false;
      }
      vTaskDelay(1);
      freeAfter = std::min(freeAfter, uxTaskGetStackHighWaterMark(serverTask));
    }
    if (clientEvents.connectionCount != 1) {
      ESP_LOGE(kLogTag, "Expected one persistent TCP connection, observed %u",
               static_cast<unsigned>(clientEvents.connectionCount));
      return false;
    }

    sample = {freeBefore, freeAfter, serverConfig.stack_size};
    return true;
  }

  auto measureRequestLatency(bool useWrapper, TimingSummary& result) -> bool {
    RawServer rawServer;
    brilliant::ESPHttp::Server wrapperServer;
    httpd_handle_t serverHandle = nullptr;

    if (useWrapper) {
      if (wrapperServer.start() ||
          wrapperServer.get(kRequestPath, &sendBenchmarkResponse)) {
        return false;
      }
      serverHandle = wrapperServer.handle();
    } else {
      if (!rawServer.start()) {
        return false;
      }
      serverHandle = rawServer.handle();
      httpd_uri_t uri{};
      uri.uri = kRequestPath;
      uri.method = HTTP_GET;
      uri.handler = &sendBenchmarkResponse;
      if (httpd_register_uri_handler(serverHandle, &uri) != ESP_OK) {
        return false;
      }
    }

    ClientEvents clientEvents{};
    esp_http_client_config_t config{};
    config.url = kRequestUrl;
    config.timeout_ms = kRequestTimeoutMs;
    config.event_handler = &countClientConnections;
    config.user_data = &clientEvents;
    auto handle = esp_http_client_init(&config);
    if (handle == nullptr) {
      ESP_LOGE(kLogTag, "Failed to initialize HTTP client");
      return false;
    }
    HttpClient client(handle);
    if (const auto result = esp_http_client_set_header(
            client.get(), "Connection", "keep-alive");
        result != ESP_OK) {
      ESP_LOGE(kLogTag, "Failed to set HTTP keep-alive header: %s",
               esp_err_to_name(result));
      return false;
    }

    std::int64_t elapsedUs{};
    if (!performRequestBatch(client.get(), kWarmupRequests, elapsedUs)) {
      return false;
    }

    std::array<std::int64_t, kMeasuredRuns> times{};
    for (auto& time : times) {
      if (!performRequestBatch(client.get(), kRequestsPerRun, time)) {
        return false;
      }
    }
    if (clientEvents.connectionCount != 1) {
      ESP_LOGE(kLogTag, "Expected one persistent TCP connection, observed %u",
               static_cast<unsigned>(clientEvents.connectionCount));
      return false;
    }
    ESP_LOGI(kLogTag, "%s benchmark reused one TCP connection",
             useWrapper ? "Wrapper" : "Raw ESP-IDF");
    result = summarize(times);
    return true;
  }

  auto runRequestBenchmarks() -> bool {
    TimingSummary raw{};
    TimingSummary wrapper{};
    ESP_LOGI(kLogTag, "Starting raw ESP-IDF loopback request benchmark");
    if (!measureRequestLatency(false, raw)) {
      return false;
    }

    ESP_LOGI(kLogTag, "Starting wrapper loopback request benchmark");
    if (!measureRequestLatency(true, wrapper)) {
      return false;
    }

    ESP_LOGI(kLogTag,
             "persistent-connection loopback GET "
             "requests/run=%u warmup=%u samples=%u "
             "raw total median/min/max=%lld/%lld/%lld us "
             "(%.2f us/request); wrapper=%lld/%lld/%lld us "
             "(%.2f us/request)",
             static_cast<unsigned>(kRequestsPerRun),
             static_cast<unsigned>(kWarmupRequests),
             static_cast<unsigned>(kMeasuredRuns),
             static_cast<long long>(raw.medianUs),
             static_cast<long long>(raw.minUs),
             static_cast<long long>(raw.maxUs),
             static_cast<double>(raw.medianUs) / kRequestsPerRun,
             static_cast<long long>(wrapper.medianUs),
             static_cast<long long>(wrapper.minUs),
             static_cast<long long>(wrapper.maxUs),
             static_cast<double>(wrapper.medianUs) / kRequestsPerRun);
    return true;
  }

}  // namespace

TEST_CASE("HTTP endpoint registration and heap benchmarks",
          "[benchmark][http][heap]") {
  TEST_ASSERT_TRUE(runRegistrationBenchmarks());
}

TEST_CASE("HTTP server task stack benchmarks", "[benchmark][http][stack]") {
  TEST_ASSERT_TRUE(runStackBenchmarks());
}

TEST_CASE("HTTP loopback request latency benchmark", "[benchmark][http]") {
  TEST_ASSERT_TRUE(runRequestBenchmarks());
}
