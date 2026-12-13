[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT) <a href="https://www.buymeacoffee.com/dvd0bvb" target="_blank"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy Me A Coffee" style="height:20px !important;width: 80px !important;" ></a>

# BrilliantESPHttp

BrilliantESPHttp is a modern C++ wrapper around ESP-IDF's `esp_http_server`.
Its RAII-managed `Server` starts and stops the HTTP server, registers GET and
POST callbacks or `EndpointHandler` objects, and reports errors through
`std::error_code`. The server owns registered handlers and supports removing
individual or all endpoints. Applications remain responsible for ESP-NETIF
setup and network connectivity.

The `serveStatic()` helpers create handlers for filesystem files, borrowed
`std::span` buffers, or owned `std::vector` buffers. File content types are
inferred for `.js`, `.html`, and `.css`; buffer handlers accept explicit
`Content-Type` and `Content-Encoding` options. Callers must keep span storage
alive while the handler is registered; vector-backed handlers own their
content.

When `CONFIG_HTTPD_WS_SUPPORT` is enabled, `Server` can register WebSocket
endpoints with `addWs()`. The endpoint callback handles the handshake and
frames using ESP-IDF's WebSocket APIs; this component does not add a higher-level
message abstraction.

The `test/` directory contains an ESP-IDF Unity application covering server
lifecycle, handlers, static content, and WebSocket frames. Unity benchmark
tests compare wrapper endpoint registration, removal, heap use, and loopback
request latency with direct ESP-IDF usage. Stack benchmarks sample the HTTP
server task itself; results are logged and vary by target and configuration.

## Benchmark results

Benchmarks were built for an ESP32 target with optimizations enabled (`-O2`)
and a 160 MHz CPU frequency. Registration and removal timings below are
medians over five measured runs, after two warm-ups. Registered heap is the
change in free 8-bit-capable heap after adding all handlers.

| Handlers | Register raw / wrapper (us) | Remove raw / wrapper (us) | Registered heap raw / wrapper (B) | Wrapper extra (B) |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 60 / 153 | 28 / 77 | 44 / 96 | 52 |
| 4 | 132 / 324 | 60 / 126 | 176 / 384 | 208 |
| 8 | 242 / 540 | 104 / 207 | 352 / 764 | 412 |

For these short benchmark URIs, the wrapper adds about 52 B of heap per
registered handler over direct ESP-IDF usage.

HTTP server task stack measurements use FreeRTOS' high-water mark for the
ESP-IDF `httpd` task, whose default stack size is 4,096 B. For each handler
count, the benchmark registers the endpoints, then sends two warm-up and five
measured requests to the last registered endpoint. It reports additional peak
stack use during request handling beyond the pre-request watermark, as well as
the total task peak since task creation, including server startup and endpoint
registration. These measurements include the wrapper's request-handler
dispatch path so they describe the HTTP server task stack usage.

| Handlers | Additional peak raw / wrapper (B) | Total peak raw / wrapper (B) |
| ---: | ---: | ---: |
| 1 | 624 / 656 | 1,592 / 1,628 |
| 4 | 624 / 656 | 1,596 / 1,628 |
| 8 | 624 / 656 | 1,596 / 1,628 |

In these measurements, the wrapper's request path used 32 B more additional
stack than direct ESP-IDF usage. Total peak was 1,628 B for the wrapper and
1,592–1,596 B for direct ESP-IDF, with no increase as the handler count grew.

Loopback request timings use one persistent TCP connection per implementation.
Values are medians over five batches of 20 requests, after two warm-up requests.

| Implementation | Batch median [min, max] (us) | Median per request (us) |
| --- | ---: | ---: |
| Direct ESP-IDF | 4,750,035 [4,749,879, 4,999,914] | 237,501.75 |
| Wrapper | 4,750,060 [4,749,799, 4,999,975] | 237,503.00 |

The loopback request timings are nearly identical and are dominated by HTTP/TCP
stack latency, so they do not meaningfully distinguish endpoint dispatch cost.
Measurements vary by target and configuration and are not performance
guarantees.
