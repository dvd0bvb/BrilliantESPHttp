idf_component_register(
  SRCS
    "main.cpp"
    "ServerTests.cpp"
    "GenericEndpointHandlerTests.cpp"
    "FileEndpointHandlerTests.cpp"
    "BufferEndpointHandlerTests.cpp"
    "OwningBufferEndpointHandlerTests.cpp"
    "WebSocketTests.cpp"
    "HttpBenchmarks.cpp"
  REQUIRES 
    BrilliantESPHttp
  PRIV_REQUIRES
    esp_http_client
    esp_event
    esp_netif
    esp_websocket_client
    esp_timer
    heap
    unity
  PRIV_INCLUDE_DIRS
    "../../src"
  WHOLE_ARCHIVE
)

littlefs_create_partition_image(storage littlefs FLASH_IN_PROJECT)
